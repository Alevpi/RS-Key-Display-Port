cmake_minimum_required(VERSION 3.13)

include(${PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(rs_key_display_port C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(rs_key_display_169
    src/main.c
)

target_link_libraries(rs_key_display_169
    pico_stdlib
    hardware_spi
)

pico_enable_stdio_usb(rs_key_display_169 1)
pico_enable_stdio_uart(rs_key_display_169 0)

pico_add_extra_outputs(rs_key_display_169)
