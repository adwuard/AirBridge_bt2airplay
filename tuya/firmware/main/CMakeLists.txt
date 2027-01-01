set(audio "${CMAKE_CURRENT_LIST_DIR}/../../../standalone/main")
set(files main.c analytics.c settings.c controls.c oled.c status_led.c buffer.c source.c raop.c panel.c bt_devices.c)
list(TRANSFORM files PREPEND "${audio}/")
idf_component_register(SRCS ${files} cloud.c dp.c
    INCLUDE_DIRS "." "${audio}"
    PRIV_REQUIRES port tuyaopen-core espressif__mdns bt nvs_flash esp_wifi esp_netif esp_event esp_app_format
      esp_http_server lwip esp_driver_rmt esp_driver_gpio esp_driver_i2c esp_timer esp_psram esp_partition
    EMBED_FILES "${audio}/channels.raw")
target_compile_definitions(${COMPONENT_LIB} PRIVATE AIRBRIDGE_TUYA=1 AB04_RGB=1)
option(AB_SETUP_DIAG "Log non-sensitive cloud connection stages on UART" OFF)
if(AB_SETUP_DIAG)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE AB_SETUP_DIAG=1)
endif()
target_link_libraries(${COMPONENT_LIB} PRIVATE tuyaopen-headers)
# Rescan Core and port archives to resolve cyclic SDK references on IDF 5.
set(group "-Wl,--start-group")
foreach(lib IN LISTS TUYAOPEN_CORE_LIBS)
  get_target_property(t ${lib} TYPE)
  if(NOT t STREQUAL "INTERFACE_LIBRARY")
    list(APPEND group "$<TARGET_FILE:${lib}>")
  endif()
endforeach()
target_link_libraries(${COMPONENT_LIB} PRIVATE ${group} "$<TARGET_FILE:tuyaopen-port>" "-Wl,--end-group")
# Keep the per-packet DSP and RTP path fast even on size-optimized builds.
set_source_files_properties("${audio}/raop.c" "${audio}/buffer.c" PROPERTIES COMPILE_OPTIONS "-O2")
