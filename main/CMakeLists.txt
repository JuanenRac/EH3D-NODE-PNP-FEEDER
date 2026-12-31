# EH3D-NODE-PNP-FEEDER - the firmware: the panel and the machine part (off until the settings switch it on). The board profile (Kconfig, sdkconfig.board.<board>) builds the W5500 driver only for s3-eth; the REQUIRES cannot depend on it (ESP-IDF reads them before
# sdkconfig is loaded). Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
set(EH3D_SOURCES "api_shared.cpp" "app_main.cpp" "clock_sync.cpp" "entropy.cpp" "improv_serial.cpp" "log_buffer.cpp" "machine_board.cpp" "network.cpp" "node_guard.cpp" "node_store.cpp" "psram_mem.cpp"
                 "task_health.cpp" "tls_cert.cpp" "web_server.cpp")
set(EH3D_REQUIRES driver esp_driver_gpio esp_event esp_netif esp_timer esp_wifi esp_http_server esp_https_server esp-tls app_update espcoredump esp_partition esp_app_format mbedtls
                  bootloader_support nvs_flash lwip esp_hw_support esp_system heap log freertos esp_eth esp_driver_spi spi_flash esp_driver_uart esp_adc esp_driver_i2c esp_driver_ledc)
if(CONFIG_EH3D_BOARD_S3_ETH)
  list(APPEND EH3D_SOURCES "board_ethernet.cpp")
endif()
idf_component_register(SRCS ${EH3D_SOURCES}
                       INCLUDE_DIRS "." ".."
                       REQUIRES ${EH3D_REQUIRES})
if(CONFIG_EH3D_BOARD_S3_ETH)
  target_compile_definitions(${COMPONENT_LIB} PRIVATE EH3D_BOARD_S3_ETH=1)
endif()

# The web panel (panel/) is compressed at configure time and embedded in the firmware.
set(EH3D_PANEL_DIR "${PROJECT_DIR}/panel")
set(EH3D_PANEL_OUT "${CMAKE_CURRENT_BINARY_DIR}/panel")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
execute_process(COMMAND ${Python3_EXECUTABLE} "${PROJECT_DIR}/tools/pack_panel.py" "${EH3D_PANEL_DIR}" "${EH3D_PANEL_OUT}" RESULT_VARIABLE EH3D_PACK_RESULT)
if(NOT EH3D_PACK_RESULT EQUAL 0)
  message(FATAL_ERROR "tools/pack_panel.py failed")
endif()
foreach(asset index.html app.js style.css text.js)
  set_property(DIRECTORY "${COMPONENT_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${EH3D_PANEL_DIR}/${asset}")
endforeach()
foreach(asset index.html app.js style.css)
  target_add_binary_data(${COMPONENT_LIB} "${EH3D_PANEL_OUT}/${asset}.gz" BINARY)
endforeach()
