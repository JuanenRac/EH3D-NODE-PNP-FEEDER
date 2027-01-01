// =============================================================================
// EH3D-NODE-PNP-FEEDER - main/app_main.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
/*
 * The panel firmware of this node: the settings in flash, the network (Ethernet or Wi-Fi, with the set-up access point), the Improv Wi-Fi set-up over the USB cable and the web panel with its
 * users, and the machine part (main/machine_board.cpp), which is off until it is switched on in the settings. Nothing here has run on a board.
 */
#include <cstdint>
#include <cstdio>
extern "C" {
#include "driver/gpio.h"
#include "esp_app_desc.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"
}
#include "clock_sync.hpp"
#include "core/netplan.hpp"
#include "core/own_network.hpp"
#include "improv_serial.hpp"
#include "log_buffer.hpp"
#include "machine_board.hpp"
#include "network.hpp"
#include "node_guard.hpp"
#include "node_store.hpp"
#include "psram_mem.hpp"
#include "web_server.hpp"

namespace {
constexpr char kTag[] = "eh3d-pnp-feeder";

// While the node has no user, says every 15 seconds how to set it up. The code appears only here, on the USB console.
void setup_reminder_task(void*) {
  for (;;) {
    if (!eh3d::store::users_empty()) vTaskDelete(nullptr);
    const eh3d::network::Status n = eh3d::network::status();
    // printed, not logged: the log is kept for the panel, where an account that only looks could read the code
    std::printf("SETUP: this node has no user yet. Join the Wi-Fi \"%s\", open http://192.168.4.1/ and enter the setup code %s\n", n.ap_ssid.empty() ? "EH3D-SETUP-..." : n.ap_ssid.c_str(),
                eh3d::store::setup_code().c_str());
    vTaskDelay(pdMS_TO_TICKS(15000));
  }
}

#if CONFIG_EH3D_BOOT_FACTORY_RESET
// Holding the BOOT button for 8 seconds in the first 30 after power-up erases the settings and the users: the node is back in setup.
void boot_button_task(void*) {
  constexpr gpio_num_t kButton = GPIO_NUM_0;
  gpio_config_t io{};
  io.pin_bit_mask = 1ULL << kButton;
  io.mode = GPIO_MODE_INPUT;
  io.pull_up_en = GPIO_PULLUP_ENABLE;
  gpio_config(&io);
  int held_ms = 0;
  for (int elapsed_ms = 0; elapsed_ms < 30000; elapsed_ms += 100) {
    held_ms = gpio_get_level(kButton) == 0 ? held_ms + 100 : 0;
    if (held_ms >= 8000) {
      ESP_LOGW(kTag, "BOOT held for 8 s: erasing the settings and the users");
      eh3d::store::factory_reset();
      eh3d::machine::stop_for_restart();
      eh3d::network::disconnect_before_restart();
      esp_restart();
    }
    vTaskDelay(pdMS_TO_TICKS(100));
  }
  vTaskDelete(nullptr);
}
#endif

bool g_machine_expected = false;   // the settings switch the machine part on, so a new image has to run it

// A freshly installed firmware is on probation: it is confirmed once the panel is up, the node can be reached and, when it is switched on, the machine part has run for a while; else the boot
// loader goes back to the previous image.
void confirm_firmware_task(void* argument) {
  const bool panel_ok = argument != nullptr;
  const esp_partition_t* running = esp_ota_get_running_partition();
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(running, &state) == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY) {
    if (!panel_ok) {
      ESP_LOGE(kTag, "the new firmware could not start its panel: going back to the previous one");
      esp_ota_mark_app_invalid_rollback_and_reboot();
    }
    std::uint32_t good_s = 0;
    bool reachable = false;
    for (int waited = 0; waited < 360 && !eh3d::nodeguard::image_may_be_confirmed(good_s, panel_ok, reachable); waited += 5) {
      vTaskDelay(pdMS_TO_TICKS(5000));
      const eh3d::network::Status link = eh3d::network::status();
      reachable = link.has_ip || link.ap_active;
      const bool machine_ok = !g_machine_expected || eh3d::machine::running();
      good_s = reachable && machine_ok ? good_s + 5 : 0;
    }
    if (!eh3d::nodeguard::image_may_be_confirmed(good_s, panel_ok, reachable)) {
      ESP_LOGE(kTag, "the new firmware could not be reached on any network or did not run the machine part: going back to the previous one");
      esp_ota_mark_app_invalid_rollback_and_reboot();
    }
    esp_ota_mark_app_valid_cancel_rollback();
    ESP_LOGI(kTag, "the new firmware is confirmed");
  }
  vTaskDelete(nullptr);
}
}  // namespace

extern "C" void app_main() {
  eh3d::logbuf::start();
  eh3d::memory::install_tls_allocator();   // TLS memory: the external RAM, and the internal one where a board has none
  eh3d::memory::start_monitor();           // the log says the state of the memory every minute
  eh3d::store::init();
  ESP_ERROR_CHECK(esp_event_loop_create_default());
  const eh3d::config::Settings settings = eh3d::store::settings();
  const bool setup = eh3d::store::users_empty();
  ESP_LOGI(kTag, "EH3D-NODE-PNP-FEEDER %s, firmware %s, MAC tail %s%s", settings.node_id.c_str(), esp_app_get_description()->version, eh3d::store::mac_tail().c_str(), setup ? ", NOT SET UP YET" : "");
  if (eh3d::store::settings_are_stored()) {
    const eh3d::config::Problems problems = eh3d::config::validate(settings);
    for (const eh3d::config::Problem& problem : problems) ESP_LOGE(kTag, "settings problem: %s (%s)", problem.path.c_str(), problem.code.c_str());
  }

  const eh3d::netplan::Plan plan = eh3d::netplan::plan_network(settings, setup, eh3d::store::setup_code(), eh3d::store::mac_tail(), eh3d::store::mac_sum());
  const bool network_ok = eh3d::network::start(settings, plan);
  if (network_ok && !plan.ap.enabled) {
    // Without an address after 90 s (no cable, no Wi-Fi it can join) the node would be unreachable: it opens the set-up access point again, keyed like the node's own network when it has a key.
    eh3d::netplan::Plan rescue = eh3d::netplan::plan_network(settings, true, eh3d::store::setup_code(), eh3d::store::mac_tail(), eh3d::store::mac_sum());
    eh3d::ownnet::use_own_key(rescue, settings);
    eh3d::network::arm_rescue(rescue, 90);
  }
  if (!network_ok) ESP_LOGE(kTag, "the network could not be started: the node stays local");
  else eh3d::nodeguard::subsystem_up(eh3d::nodeguard::kSubNetwork);
  eh3d::clocksync::start(settings);
  eh3d::improv_serial::start();   // Improv Wi-Fi over the USB cable (ESP Web Tools)
  const bool panel_ok = network_ok && eh3d::web::start(settings);
  if (panel_ok) eh3d::nodeguard::subsystem_up(eh3d::nodeguard::kSubPanel);
  eh3d::machine::start(settings);   // touches no pin unless the settings switch the machine part on

  // A periodic, unconditional restart the panel can turn on (0: never).
  if (settings.auto_restart_hours > 0) eh3d::web::restart_after(static_cast<unsigned>(settings.auto_restart_hours) * 3600u * 1000u, true);

  if (setup) xTaskCreate(setup_reminder_task, "setup-hint", 3072, nullptr, 2, nullptr);
#if CONFIG_EH3D_BOOT_FACTORY_RESET
  xTaskCreate(boot_button_task, "boot-button", 3072, nullptr, 2, nullptr);
#endif
  g_machine_expected = settings.machine.enabled;
  xTaskCreate(confirm_firmware_task, "confirm", 3072, panel_ok ? reinterpret_cast<void*>(1) : nullptr, 2, nullptr);
}
