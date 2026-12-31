# The Tuya sources stay pristine. Make two narrow build-tree substitutions
# for the pinned Core snapshot and fail the build if the expected source moves.
function(ab_adjust target basename)
    get_target_property(srcs ${target} SOURCES)
    set(new_sources)
    set(matched FALSE)
    foreach(src IN LISTS srcs)
        get_filename_component(name "${src}" NAME)
        if(name STREQUAL basename)
            set(matched TRUE)
            file(READ "${src}" before)
            if(name STREQUAL "tuya_cert_manager.c")
                # Avoid clipping the decimal CA count, using the same
                # NUL-terminated decimal encoding read by Core.
                string(REPLACE "char ca_cnt_str[5]" "char ca_cnt_str[12]" after "${before}")
                string(REPLACE "snprintf(ca_cnt_str, 5," "snprintf(ca_cnt_str, sizeof ca_cnt_str," after "${after}")
                string(REPLACE "(uint8_t *)ca_cnt_str, 5)" "(uint8_t *)ca_cnt_str, sizeof ca_cnt_str)" after "${after}")
            else()
                # The transport otherwise includes both bundled and IDF
                # TLS configs, yielding conflicting record length defines.
                string(REPLACE "#include \"tuya_tls_config.h\"" "" after "${before}")
            endif()
            if(after STREQUAL before)
                message(FATAL_ERROR "Unexpected upstream ${name}")
            endif()
            set(src "${CMAKE_CURRENT_BINARY_DIR}/ab_${name}")
            file(CONFIGURE OUTPUT "${src}" CONTENT "${after}" @ONLY)
        endif()
        list(APPEND new_sources "${src}")
    endforeach()
    if(NOT matched)
        message(FATAL_ERROR "Missing Core source ${basename}")
    endif()
    set_property(TARGET ${target} PROPERTY SOURCES "${new_sources}")
endfunction()
ab_adjust(tuya_cloud_service tuya_cert_manager.c)
ab_adjust(tuya_transport tls_transporter.c)

# ESP-IDF uses separate TX/RX limits. With no symmetric MAX_CONTENT_LEN
# macro, TuyaOpen falls back to a 1 KiB maximum TLS fragment. That can
# split a handshake message across records, unsupported by this IDF client.
# Use TuyaOpen's 4 KiB option only for the transport, keeping the IDF
# library, certificate checks and the existing 16 KiB RX buffer unchanged.
if(CONFIG_MBEDTLS_SSL_IN_CONTENT_LEN LESS 4096 OR CONFIG_MBEDTLS_SSL_OUT_CONTENT_LEN LESS 4096)
    message(FATAL_ERROR "AirBridge requires at least 4096 bytes for each TLS buffer")
endif()
target_compile_definitions(tuya_transport PRIVATE ENABLE_MBEDTLS_SSL_MAX_CONTENT_LEN=4096)
