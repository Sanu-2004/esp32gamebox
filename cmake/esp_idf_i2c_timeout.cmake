# Replace the affected driver source in this build only.
# Upstream reference: https://github.com/espressif/esp-idf/commit/0cac6d3780e427c96d6e5f2d978f261f14f586c6
idf_component_get_property(pixel_i2c_target esp_driver_i2c COMPONENT_LIB)
idf_component_get_property(pixel_i2c_dir esp_driver_i2c COMPONENT_DIR)
set(pixel_i2c_source "${pixel_i2c_dir}/i2c_master.c")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${pixel_i2c_source}")
file(READ "${pixel_i2c_source}" pixel_i2c_text)

set(pixel_i2c_unbounded [=[            while (i2c_ll_is_bus_busy(hal->dev)) {
                __asm__ __volatile__("nop");
            }]=])
string(FIND "${pixel_i2c_text}" "${pixel_i2c_unbounded}" pixel_i2c_match)
if(NOT pixel_i2c_match EQUAL -1)
    string(REPLACE "${pixel_i2c_unbounded}" [=[#include "i2c_nack_recovery.inc"]=]
        pixel_i2c_patched "${pixel_i2c_text}")
    set(pixel_i2c_generated "${CMAKE_CURRENT_BINARY_DIR}/pixel32-sdk/i2c_master.c")
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/pixel32-sdk")
    file(WRITE "${pixel_i2c_generated}" "${pixel_i2c_patched}")
    get_target_property(pixel_i2c_sources "${pixel_i2c_target}" SOURCES)
    list(FILTER pixel_i2c_sources EXCLUDE REGEX "(^|/)i2c_master[.]c$")
    set_property(TARGET "${pixel_i2c_target}" PROPERTY SOURCES "${pixel_i2c_sources}")
    target_sources("${pixel_i2c_target}" PRIVATE "${pixel_i2c_generated}")
    target_include_directories("${pixel_i2c_target}" PRIVATE
        "${pixel_i2c_dir}" "${CMAKE_CURRENT_LIST_DIR}/../components/pixel_platform_esp32")
    message(STATUS "PIXEL-32: bounding ESP-IDF I2C NACK recovery")
endif()
