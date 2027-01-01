idf_component_register(SRCS "status_led.c" "oled.c" "controls.c" "settings.c" "main.c" "raop.c" "source.c" "buffer.c" "panel.c"
  PRIV_REQUIRES bt espressif__mdns nvs_flash esp_wifi esp_netif esp_event esp_http_server lwip esp_driver_rmt esp_driver_gpio esp_driver_i2c esp_timer esp_psram esp_partition
  EMBED_TXTFILES "index.html" EMBED_FILES "tone.raw" "channels.raw")
option(AB04_RGB "Drive the Waveshare GPIO27 status LED" ON)
target_compile_definitions(${COMPONENT_LIB} PRIVATE AB04_RGB=$<BOOL:${AB04_RGB}>)
# Keep the per-packet DSP and RTP path fast even on size-optimized builds.
set_source_files_properties(raop.c buffer.c PROPERTIES COMPILE_OPTIONS "-O2")
