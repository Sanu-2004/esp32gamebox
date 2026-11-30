idf_component_register(SRCS "platform_esp32.c" INCLUDE_DIRS "."
    REQUIRES pixel_core
    PRIV_REQUIRES pixel_games esp_driver_gpio esp_driver_i2c esp_adc esp_timer nvs_flash spi_flash freertos log heap)
target_compile_features(${COMPONENT_LIB} PRIVATE c_std_11)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Wshadow -Wstrict-prototypes)

