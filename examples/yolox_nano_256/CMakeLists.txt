# Raspberry Pi Pico 2 project: needs PICO_SDK_PATH, fetches the TiGrIS runtime and CMSIS-NN.
cmake_minimum_required(VERSION 3.25)

set(PICO_BOARD pico2 CACHE STRING "Board type")
set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type")
set(CMAKE_C_FLAGS_RELEASE "-O2 -DNDEBUG" CACHE STRING "" FORCE)
include($ENV{PICO_SDK_PATH}/pico_sdk_init.cmake)
project(yolox_nano_256 C CXX ASM)
pico_sdk_init()

set(TIGRIS_RELEASE 0.17.0)
set(CMSIS_PATH ${PICO_SDK_PATH}/src/rp2_common/cmsis/stub)
set(CMSIS_OPTIMIZATION_LEVEL "-O2")
include(FetchContent)
FetchContent_Declare(tigris_runtime
    GIT_REPOSITORY https://github.com/raws-labs/tigris-runtime.git
    GIT_TAG v${TIGRIS_RELEASE}
    SOURCE_SUBDIR __sources_only__)
FetchContent_Declare(cmsis_nn
    GIT_REPOSITORY https://github.com/ARM-software/CMSIS-NN.git
    GIT_TAG 13c97dbb6f781d4aab38ed34e6e441f42b79aff4)
FetchContent_MakeAvailable(tigris_runtime cmsis_nn)
target_compile_options(cmsis-nn PRIVATE -w)

file(GLOB RUNTIME ${tigris_runtime_SOURCE_DIR}/src/*.c)
set_source_files_properties(${RUNTIME} PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
add_executable(yolox_nano_256 main.c data.S ${RUNTIME})
target_include_directories(yolox_nano_256 PRIVATE ${CMAKE_CURRENT_LIST_DIR} ${tigris_runtime_SOURCE_DIR}/include)
target_compile_definitions(yolox_nano_256 PRIVATE TIGRIS_HAS_CMSIS_NN
    TIGRIS_OP_CONFIG="${CMAKE_CURRENT_LIST_DIR}/model_kernels.h"
    TIGRIS_RELEASE="${TIGRIS_RELEASE}")
set_source_files_properties(data.S PROPERTIES OBJECT_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/yolox_nano_256.tgrs;${CMAKE_CURRENT_LIST_DIR}/photos.rgb")
target_link_libraries(yolox_nano_256 pico_stdlib cmsis-nn)
pico_enable_stdio_usb(yolox_nano_256 1)
pico_enable_stdio_uart(yolox_nano_256 0)
pico_add_extra_outputs(yolox_nano_256)
