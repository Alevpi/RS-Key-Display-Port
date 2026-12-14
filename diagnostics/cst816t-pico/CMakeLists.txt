cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico2 CACHE STRING "RP2350A board")
set(PICO_PLATFORM rp2350-arm-s CACHE STRING "RP2350 secure ARM platform")
set(PICO_FLASH_SIZE_BYTES 16777216 CACHE STRING "Waveshare 16 MiB flash")

if(NOT PICO_SDK_PATH)
    message(FATAL_ERROR "PICO_SDK_PATH must point to the Raspberry Pi Pico SDK checkout")
endif()
include(${PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(rskey_touch_diagnostic C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(rskey-touch-diagnostic
    touch-diagnostic.c
)

target_link_libraries(rskey-touch-diagnostic
    pico_stdlib
    hardware_spi
    hardware_i2c
)

pico_enable_stdio_uart(rskey-touch-diagnostic 0)
pico_enable_stdio_usb(rskey-touch-diagnostic 0)
pico_add_extra_outputs(rskey-touch-diagnostic)
