cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
set(COMPONENTS main)
set(PROJECT_VER "1.0.0")
project(pixel32)
include(cmake/esp_idf_i2c_timeout.cmake)

