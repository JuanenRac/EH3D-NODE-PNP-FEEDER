// =============================================================================
// EH3D-NODE-PNP-FEEDER - main/machine_board.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The BoardPort of core/feeder_machine.hpp on the ESP32-S3: GPIO for the motor and the sensors, the first converter for the tension, UART2 for RS-485, the TWAI controller for
// CAN, two open-drain pins (node) or the I2C slave controller (feeder) for I2C, the LED PWM
// for a servo, UART1 for the driver of the motor and one TCP port for the orders. Nothing here has run on a board.
#include "machine_board.hpp"

#include <cstring>
#include <new>

extern "C" {
#include "driver/gpio.h"
#include "driver/i2c_slave.h"
#include "driver/ledc.h"
#include "driver/twai.h"
#include "driver/uart.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
}

#include <atomic>

#include "core/admin_sources.hpp"
#include "core/feeder_machine.hpp"
#include "node_guard.hpp"

namespace eh3d::machine {
namespace {

constexpr char kTag[] = "machine";
constexpr uart_port_t kChainUart = UART_NUM_2;
constexpr uart_port_t kDriverUart = UART_NUM_1;
constexpr ledc_timer_t kServoTimer = LEDC_TIMER_0;
constexpr ledc_channel_t kServoChannel = LEDC_CHANNEL_0;
constexpr std::uint32_t kServoFullDuty = 1u << 14;
constexpr std::uint32_t kServoPeriodUs = 20000;

// One write of the I2C master, as the interrupt hands it to the task. A frame of the chain is shorter.
struct I2cChunk {
  std::uint8_t length;
  std::uint8_t data[64];
};

IRAM_ATTR bool i2c_received(i2c_slave_dev_handle_t, const i2c_slave_rx_done_event_data_t* event, void* queue) {
  I2cChunk chunk{};
  chunk.length = static_cast<std::uint8_t>(event->length < sizeof chunk.data ? event->length : sizeof chunk.data);
  std::memcpy(chunk.data, event->buffer, chunk.length);
  BaseType_t woken = pdFALSE;
  xQueueSendFromISR(static_cast<QueueHandle_t>(queue), &chunk, &woken);
  return woken == pdTRUE;
}

class EspBoard : public pnp_feeder::BoardPort {
public:
  explicit EspBoard(std::string sources) : sources_(std::move(sources)) {}

  bool open_port(std::uint16_t port) {
    listener_ = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
    if (listener_ < 0) return false;
    const int yes = 1;
    setsockopt(listener_, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);
    if (bind(listener_, reinterpret_cast<sockaddr*>(&address), sizeof address) != 0 || listen(listener_, 4) != 0) return false;
    return fcntl(listener_, F_SETFL, fcntl(listener_, F_GETFL, 0) | O_NONBLOCK) == 0;
  }

  std::uint32_t now_ms() const override { return static_cast<std::uint32_t>(esp_timer_get_time() / 1000); }
  void sleep_ms(std::uint32_t ms) override { vTaskDelay(pdMS_TO_TICKS(ms) > 0 ? pdMS_TO_TICKS(ms) : 1); }
  void wait_us(std::uint32_t us) override { esp_rom_delay_us(us); }

  void setup_output(int pin, bool level_high) override {
    const gpio_num_t gpio = static_cast<gpio_num_t>(pin);
    gpio_reset_pin(gpio);
    gpio_set_level(gpio, level_high ? 1 : 0);
    gpio_set_direction(gpio, GPIO_MODE_INPUT_OUTPUT);
  }
  void setup_input(int pin, bool pull_up) override {
    const gpio_num_t gpio = static_cast<gpio_num_t>(pin);
    gpio_reset_pin(gpio);
    gpio_set_direction(gpio, GPIO_MODE_INPUT);
    gpio_set_pull_mode(gpio, pull_up ? GPIO_PULLUP_ONLY : GPIO_FLOATING);
  }
  void write_digital(int pin, bool level_high) override { gpio_set_level(static_cast<gpio_num_t>(pin), level_high ? 1 : 0); }
  bool read_digital(int pin) override { return gpio_get_level(static_cast<gpio_num_t>(pin)) != 0; }

  int read_analog(int pin) override {
    adc_unit_t unit;
    adc_channel_t channel;
    if (adc_oneshot_io_to_channel(pin, &unit, &channel) != ESP_OK || unit != ADC_UNIT_1) return -1;
    if (adc_ == nullptr) {
      adc_oneshot_unit_init_cfg_t init{};
      init.unit_id = ADC_UNIT_1;
      if (adc_oneshot_new_unit(&init, &adc_) != ESP_OK) { adc_ = nullptr; return -1; }
    }
    if ((adc_ready_ & (1u << channel)) == 0) {
      adc_oneshot_chan_cfg_t config{};
      config.atten = ADC_ATTEN_DB_12;
      config.bitwidth = ADC_BITWIDTH_12;
      if (adc_oneshot_config_channel(adc_, channel, &config) != ESP_OK) return -1;
      adc_ready_ |= 1u << channel;
    }
    int raw = 0;
    return adc_oneshot_read(adc_, channel, &raw) == ESP_OK ? raw : -1;
  }

  void pulse(int step_pin, std::uint32_t period_us) override {
    const gpio_num_t gpio = static_cast<gpio_num_t>(step_pin);
    gpio_set_level(gpio, 1);
    esp_rom_delay_us(2);
    gpio_set_level(gpio, 0);
    esp_rom_delay_us(period_us > 2 ? period_us - 2 : 1);
  }

  void serial_begin(int tx_pin, int rx_pin, int baud) override { open_uart(kChainUart, tx_pin, rx_pin, baud); }
  void serial_flush_input() override { uart_flush_input(kChainUart); }
  void serial_write(const std::uint8_t* data, std::size_t length) override { uart_write_bytes(kChainUart, data, length); }
  std::vector<std::uint8_t> serial_read(std::uint32_t wait_ms) override {
    std::size_t waiting = 0;
    uart_get_buffered_data_len(kChainUart, &waiting);
    if (waiting == 0 && wait_ms > 0) {
      sleep_ms(wait_ms);
      uart_get_buffered_data_len(kChainUart, &waiting);
    }
    std::vector<std::uint8_t> bytes(waiting < 128 ? waiting : 128);
    if (bytes.empty()) return bytes;
    const int got = uart_read_bytes(kChainUart, bytes.data(), bytes.size(), 0);
    bytes.resize(got > 0 ? static_cast<std::size_t>(got) : 0);
    return bytes;
  }

  void driver_line_begin(int tx_pin, int baud) override { open_uart(kDriverUart, tx_pin, UART_PIN_NO_CHANGE, baud); }
  void driver_line_write(const std::uint8_t* data, std::size_t length) override {
    uart_write_bytes(kDriverUart, data, length);
    uart_wait_tx_done(kDriverUart, pdMS_TO_TICKS(20));
    esp_rom_delay_us(200);  // a gap between two datagrams
  }

  bool can_begin(int tx_pin, int rx_pin, int bitrate) override {
    twai_general_config_t general = TWAI_GENERAL_CONFIG_DEFAULT(static_cast<gpio_num_t>(tx_pin), static_cast<gpio_num_t>(rx_pin), TWAI_MODE_NORMAL);
    general.rx_queue_len = 32;
    twai_timing_config_t timing = TWAI_TIMING_CONFIG_250KBITS();
    if (bitrate == 125000) timing = TWAI_TIMING_CONFIG_125KBITS();
    else if (bitrate == 500000) timing = TWAI_TIMING_CONFIG_500KBITS();
    else if (bitrate == 1000000) timing = TWAI_TIMING_CONFIG_1MBITS();
    const twai_filter_config_t filter = TWAI_FILTER_CONFIG_ACCEPT_ALL();
    return twai_driver_install(&general, &timing, &filter) == ESP_OK && twai_start() == ESP_OK;
  }
  bool can_transmit(const pnp_feeder::CanFrame& frame) override {
    twai_message_t message{};
    message.identifier = frame.id;
    message.data_length_code = frame.dlc;
    std::memcpy(message.data, frame.data, sizeof frame.data);
    return twai_transmit(&message, pdMS_TO_TICKS(5)) == ESP_OK;
  }
  bool can_receive(pnp_feeder::CanFrame& frame, std::uint32_t wait_ms) override {
    twai_message_t message{};
    if (twai_receive(&message, pdMS_TO_TICKS(wait_ms)) != ESP_OK || message.extd || message.rtr || message.data_length_code > 8) return false;
    frame.id = static_cast<std::uint16_t>(message.identifier);
    frame.dlc = message.data_length_code;
    std::memcpy(frame.data, message.data, sizeof frame.data);
    return true;
  }
  bool can_bus_off() override {
    twai_status_info_t status{};
    return twai_get_status_info(&status) != ESP_OK || status.state != TWAI_STATE_RUNNING;
  }
  // After a bus-off the controller is asked to recover; when that is over it is stopped, and has to be started again.
  void can_recover() override {
    twai_status_info_t status{};
    if (twai_get_status_info(&status) != ESP_OK) return;
    if (status.state == TWAI_STATE_BUS_OFF) twai_initiate_recovery();
    else if (status.state == TWAI_STATE_STOPPED) twai_start();
  }

  void setup_open_drain(int pin) override {
    const gpio_num_t gpio = static_cast<gpio_num_t>(pin);
    gpio_reset_pin(gpio);
    gpio_set_level(gpio, 1);
    gpio_set_direction(gpio, GPIO_MODE_INPUT_OUTPUT_OD);
    gpio_set_pull_mode(gpio, GPIO_FLOATING);  // the pull-up resistors are on the bus
  }

  bool i2c_slave_begin(int sda_pin, int scl_pin, int address, bool general_call) override {
    i2c_queue_ = xQueueCreate(4, sizeof(I2cChunk));
    if (i2c_queue_ == nullptr) return false;
    i2c_slave_config_t config{};
    config.i2c_port = I2C_NUM_0;
    config.sda_io_num = static_cast<gpio_num_t>(sda_pin);
    config.scl_io_num = static_cast<gpio_num_t>(scl_pin);
    config.clk_source = I2C_CLK_SRC_DEFAULT;
    config.send_buf_depth = 256;
    config.receive_buf_depth = 256;
    config.slave_addr = static_cast<std::uint16_t>(address);
    config.addr_bit_len = I2C_ADDR_BIT_LEN_7;
    config.flags.broadcast_en = general_call ? 1 : 0;
    if (i2c_new_slave_device(&config, &i2c_slave_) != ESP_OK) return false;
    i2c_slave_event_callbacks_t callbacks{};
    callbacks.on_receive = i2c_received;
    return i2c_slave_register_event_callbacks(i2c_slave_, &callbacks, i2c_queue_) == ESP_OK;
  }
  std::vector<std::uint8_t> i2c_slave_take(std::uint32_t wait_ms) override {
    std::vector<std::uint8_t> bytes;
    I2cChunk chunk{};
    TickType_t wait = wait_ms == 0 ? 0 : (pdMS_TO_TICKS(wait_ms) > 0 ? pdMS_TO_TICKS(wait_ms) : 1);
    for (int i = 0; i < 4 && xQueueReceive(i2c_queue_, &chunk, wait) == pdTRUE; ++i) {
      bytes.insert(bytes.end(), chunk.data, chunk.data + chunk.length);
      wait = 0;
    }
    return bytes;
  }
  void i2c_slave_give(const std::vector<std::uint8_t>& bytes) override {
    std::uint32_t written = 0;
    i2c_slave_write(i2c_slave_, bytes.data(), bytes.size(), &written, 5);
  }

  bool servo_begin(int pin) override {
    ledc_timer_config_t timer{};
    timer.speed_mode = LEDC_LOW_SPEED_MODE;
    timer.duty_resolution = LEDC_TIMER_14_BIT;
    timer.timer_num = kServoTimer;
    timer.freq_hz = 50;
    timer.clk_cfg = LEDC_AUTO_CLK;
    ledc_channel_config_t channel{};
    channel.gpio_num = pin;
    channel.speed_mode = LEDC_LOW_SPEED_MODE;
    channel.channel = kServoChannel;
    channel.timer_sel = kServoTimer;
    channel.duty = 0;
    return ledc_timer_config(&timer) == ESP_OK && ledc_channel_config(&channel) == ESP_OK;
  }
  void servo_pulse(int, std::uint32_t pulse_us) override {
    ledc_set_duty(LEDC_LOW_SPEED_MODE, kServoChannel, pulse_us * kServoFullDuty / kServoPeriodUs);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, kServoChannel);
  }

  void serve(const std::function<std::string(const std::string&, std::uint32_t)>& answer) override {
    for (int handled = 0; handled < 4 && listener_ >= 0; ++handled) {
      sockaddr_in peer{};
      socklen_t length = sizeof peer;
      const int fd = accept(listener_, reinterpret_cast<sockaddr*>(&peer), &length);
      if (fd < 0) return;
      const std::uint32_t source = ntohl(peer.sin_addr.s_addr);
      if (adminsrc::allowed(source, sources_)) talk(fd, source, answer);
      close(fd);
    }
  }

private:
  static void open_uart(uart_port_t port, int tx_pin, int rx_pin, int baud) {
    uart_config_t config{};
    config.baud_rate = baud;
    config.data_bits = UART_DATA_8_BITS;
    config.parity = UART_PARITY_DISABLE;
    config.stop_bits = UART_STOP_BITS_1;
    config.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    config.source_clk = UART_SCLK_DEFAULT;
    ESP_ERROR_CHECK(uart_driver_install(port, 512, 0, 0, nullptr, 0));
    ESP_ERROR_CHECK(uart_param_config(port, &config));
    ESP_ERROR_CHECK(uart_set_pin(port, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
  }

  // One request and its answer. A client that is slow is left after 200 ms: the chain must not wait for the network.
  void talk(int fd, std::uint32_t source, const std::function<std::string(const std::string&, std::uint32_t)>& answer) {
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) & ~O_NONBLOCK);
    timeval wait{};
    wait.tv_usec = 50000;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof wait);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &wait, sizeof wait);
    std::string request;
    const std::int64_t until = esp_timer_get_time() + 200000;
    char chunk[256];
    while (request.find("\r\n\r\n") == std::string::npos && request.size() <= pnp_feeder::kMaxRequestBytes && esp_timer_get_time() < until) {
      const int n = recv(fd, chunk, sizeof chunk, 0);
      if (n == 0) break;
      if (n > 0) request.append(chunk, static_cast<std::size_t>(n));
    }
    if (request.empty()) return;
    const std::string back = answer(request, source);
    std::size_t sent = 0;
    while (sent < back.size()) {
      const int n = send(fd, back.data() + sent, back.size() - sent, 0);
      if (n <= 0) break;
      sent += static_cast<std::size_t>(n);
    }
  }

  std::string sources_;
  int listener_ = -1;
  adc_oneshot_unit_handle_t adc_ = nullptr;
  unsigned adc_ready_ = 0;
  QueueHandle_t i2c_queue_ = nullptr;
  i2c_slave_dev_handle_t i2c_slave_ = nullptr;
};

struct Run {
  EspBoard board;
  pnp_feeder::MachineSetup setup;
  pnp_feeder::NodeMachine* node = nullptr;
  pnp_feeder::FeederMachine* feeder = nullptr;
  Run(const std::string& sources, const pnp_feeder::MachineSetup& s) : board(sources), setup(s) {}
};

std::atomic<bool> g_stop_asked{false}, g_stop_done{false}, g_busy{false}, g_running{false};

void machine_task(void* argument) {
  Run& run = *static_cast<Run*>(argument);
  if (run.node != nullptr) run.node->begin();
  else run.feeder->begin();
  for (;;) {
    nodeguard::beat("machine");
    if (g_stop_asked.load()) {
      if (run.node != nullptr) run.node->make_safe();
      else run.feeder->make_safe();
      g_stop_done.store(true);
      vTaskDelay(pdMS_TO_TICKS(100));  // nothing more is driven: the restart is on its way
      continue;
    }
    if (run.node != nullptr) run.node->run_once();
    else run.feeder->run_once();
    g_busy.store(run.node != nullptr ? run.node->node().moving() : run.feeder->moving());
  }
}

}  // namespace

bool busy() { return g_busy.load(); }
bool running() { return g_running.load(); }

void stop_for_restart() {
  if (!g_running.load()) return;
  g_stop_asked.store(true);
  for (int i = 0; i < 50 && !g_stop_done.load(); ++i) vTaskDelay(pdMS_TO_TICKS(10));
}

void start(const config::Settings& settings) {
  if (!settings.machine.enabled) {
    ESP_LOGW(kTag, "the machine part is off: no bus, motor or sensor is touched");
    return;
  }
  const pnp_feeder::MachineSetup setup = pnp_feeder::load_machine(settings.machine.config, settings.machine.token);
  if (!setup.ok()) {
    for (const pnp_feeder::Problem& problem : setup.problems) ESP_LOGE(kTag, "machine setting %s: %s", problem.key.c_str(), problem.code.c_str());
    ESP_LOGE(kTag, "the machine part stays off");
    return;
  }
  Run* run = new (std::nothrow) Run(settings.admin_sources, setup);
  if (run == nullptr || !pnp_feeder::begin_chain(run->board, setup)) {
    ESP_LOGE(kTag, "the chain could not be started: the machine part stays off");
    return;
  }
  const bool node = setup.role == pnp_feeder::Role::Node;
  if (node) {
    if (!run->board.open_port(setup.feeder.port)) {
      ESP_LOGE(kTag, "the port %u of the machine could not be opened: the machine part stays off", static_cast<unsigned>(setup.feeder.port));
      return;
    }
    run->node = new (std::nothrow) pnp_feeder::NodeMachine(run->board, setup);
  } else {
    run->feeder = new (std::nothrow) pnp_feeder::FeederMachine(run->board, setup);
  }
  if (run->node == nullptr && run->feeder == nullptr) {
    ESP_LOGE(kTag, "no memory for the machine part");
    return;
  }
  nodeguard::expect_task("machine");
  if (xTaskCreate(machine_task, "machine", 12288, run, 5, nullptr) != pdPASS) {
    ESP_LOGE(kTag, "the task of the machine could not be started");
    return;
  }
  g_running.store(true);  // from here a restart has to ask the task to stop the chain first
  ESP_LOGW(kTag, "the machine part is on as %s. It has never been tried on a board", node ? "the node of the chain" : "a feeder");
}

}  // namespace eh3d::machine
