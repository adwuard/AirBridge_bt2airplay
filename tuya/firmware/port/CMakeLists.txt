# Keep the Core OS, KV and IP implementations. Replace only its NimBLE card
# with a GATT server on Bluedroid, the Classic A2DP host in this application.
idf_component_register(SRCS "" INCLUDE_DIRS ""
  REQUIRES tuyaopen-core esp_wifi esp_event esp_netif nvs_flash lwip esp_timer app_update esp_partition bt mbedtls)
set(p "${CORE}/port/esp-idf")
set(incs "${p}/interface" "${p}/include" "${p}/include/common" "${p}/include/system"
         "${p}/include/bluetooth" "${p}/src" "${p}")
file(READ "${p}/src/port_kv.c" kv)
string(REPLACE "nvs_open(KV_NVS_NAMESPACE," "nvs_open_from_partition(\"ab_cloud\", KV_NVS_NAMESPACE," kv "${kv}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/ab_kv.c" "${kv}")
add_library(tuyaopen-port STATIC "${p}/src/port_api.c" "${CMAKE_CURRENT_BINARY_DIR}/ab_kv.c" "${p}/src/port_netif.c" ab_ble.c)
target_include_directories(tuyaopen-port PUBLIC ${incs})
target_compile_definitions(tuyaopen-port PRIVATE ENABLE_BLUETOOTH=1)
target_link_libraries(tuyaopen-port PRIVATE idf::esp_wifi idf::esp_event idf::esp_netif idf::nvs_flash
    idf::lwip idf::esp_timer idf::app_update idf::esp_partition idf::bt)
target_include_directories(tuyaopen-headers INTERFACE ${incs})
target_link_libraries(tuyaopen-headers INTERFACE idf::lwip idf::mbedtls)
target_link_libraries(${COMPONENT_LIB} INTERFACE tuyaopen-port)
