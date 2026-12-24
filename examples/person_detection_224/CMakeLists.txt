# Raspberry Pi Pico 2 project: needs PICO_SDK_PATH, fetches pico-tflmicro.
cmake_minimum_required(VERSION 3.25)

set(PICO_BOARD pico2 CACHE STRING "Board type")
include($ENV{PICO_SDK_PATH}/pico_sdk_init.cmake)
project(person_detection_224 C CXX ASM)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()

# Pinned by commit; -DFETCHCONTENT_SOURCE_DIR_PICO_TFLMICRO=<path> overrides it.
include(FetchContent)
FetchContent_Declare(pico_tflmicro
    GIT_REPOSITORY https://github.com/raspberrypi/pico-tflmicro.git
    GIT_TAG dfea53b977f131dc50d7060568ad4fd355d4d71e
    SOURCE_SUBDIR __no_add_subdir__)
FetchContent_MakeAvailable(pico_tflmicro)
# EXCLUDE_FROM_ALL: its own examples and tests are not built.
add_subdirectory(${pico_tflmicro_SOURCE_DIR} ${pico_tflmicro_BINARY_DIR} EXCLUDE_FROM_ALL SYSTEM)

add_executable(person_detection_224 main.cpp data.S)
# The assembler finds the model and the photos here.
target_include_directories(person_detection_224 PRIVATE ${CMAKE_CURRENT_LIST_DIR})
set_source_files_properties(data.S PROPERTIES OBJECT_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/person_detect_224.tflite;${CMAKE_CURRENT_LIST_DIR}/photos.yuv")
target_link_libraries(person_detection_224 pico-tflmicro)
pico_enable_stdio_usb(person_detection_224 1)
pico_enable_stdio_uart(person_detection_224 0)
pico_add_extra_outputs(person_detection_224)
