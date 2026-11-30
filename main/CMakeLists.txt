idf_component_register(SRCS "main.c" REQUIRES pixel_platform_esp32 pixel_games log)
target_compile_features(${COMPONENT_LIB} PRIVATE c_std_11)
