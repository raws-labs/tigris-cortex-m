# Runs the person detector in QEMU: needs arm-none-eabi-gcc, qemu-system-arm and
# Python 3, fetches pico-tflmicro and the published model.
cmake_minimum_required(VERSION 3.25)

set(CMAKE_TOOLCHAIN_FILE ${CMAKE_CURRENT_LIST_DIR}/../../../cmake/toolchains/arm-none-eabi.cmake
    CACHE FILEPATH "Toolchain")
set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type")
set(RAM_KB 511 CACHE STRING "RAM of the chip, in KB of 1024 bytes")
project(person_detection_224_qemu C CXX ASM)
set(CMAKE_CXX_STANDARD 17)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_program(QEMU qemu-system-arm REQUIRED)

# Pinned by commit; -DFETCHCONTENT_SOURCE_DIR_<NAME>=<path> overrides one.
# pico-tflmicro's own CMSIS-NN needs the Pico SDK, so Arm's comes first in the
# include path, in a folder of the same name.
set(ARM ${CMAKE_BINARY_DIR}/arm)
include(FetchContent)
FetchContent_Declare(pico_tflmicro
    GIT_REPOSITORY https://github.com/raspberrypi/pico-tflmicro.git
    GIT_TAG dfea53b977f131dc50d7060568ad4fd355d4d71e
    SOURCE_SUBDIR __no_add_subdir__)
FetchContent_Declare(cmsis_nn
    GIT_REPOSITORY https://github.com/ARM-software/CMSIS-NN.git
    GIT_TAG 13c97dbb6f781d4aab38ed34e6e441f42b79aff4
    SOURCE_DIR ${ARM}/third_party/cmsis_nn
    SOURCE_SUBDIR __no_add_subdir__)
FetchContent_MakeAvailable(pico_tflmicro cmsis_nn)

include(${CMAKE_CURRENT_LIST_DIR}/../../../cmake/cpu.cmake)
tigris_cpu_flags(cortex-m33 CPU)
add_compile_options(${CPU} -O2 -ffunction-sections -fdata-sections
    $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti> $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-threadsafe-statics>)
add_link_options(${CPU})

set(SRC ${pico_tflmicro_SOURCE_DIR}/src)
set(CMSIS_PATH ${SRC}/third_party/cmsis)
set(CMSIS_OPTIMIZATION_LEVEL "-O2")
add_subdirectory(${cmsis_nn_SOURCE_DIR} ${cmsis_nn_BINARY_DIR} SYSTEM)
target_compile_options(cmsis-nn PRIVATE -w)

# TensorFlow Lite Micro with the operators of the model, without the two files
# that need the Pico SDK.
set(LITE ${SRC}/tensorflow/lite)
file(GLOB TFLM ${LITE}/core/*/*.cpp ${LITE}/kernels/*.cpp ${LITE}/kernels/internal/*.cpp
    ${LITE}/micro/*.cpp ${LITE}/micro/arena_allocator/*.cpp ${LITE}/micro/memory_planner/*.cpp
    ${LITE}/micro/tflite_bridge/*.cpp ${SRC}/tensorflow/compiler/mlir/lite/*/*.cpp
    ${SRC}/tensorflow/compiler/mlir/lite/core/api/*.cpp ${LITE}/micro/kernels/kernel_util.cpp)
list(FILTER TFLM EXCLUDE REGEX "/(micro_time|system_setup)\\.cpp$")
foreach(OP add concatenation conv depthwise_conv fully_connected pad quantize reduce slice softmax)
    file(GLOB OP_SOURCES ${LITE}/micro/kernels/${OP}.cpp ${LITE}/micro/kernels/${OP}_common.cpp
        ${LITE}/micro/kernels/cmsis_nn/${OP}.cpp)
    list(APPEND TFLM ${OP_SOURCES})
endforeach()
add_library(tflm STATIC ${TFLM})
target_include_directories(tflm SYSTEM PUBLIC ${ARM} ${SRC}
    ${SRC}/third_party/flatbuffers/include ${SRC}/third_party/gemmlowp ${SRC}/third_party/ruy)
target_compile_definitions(tflm PUBLIC TF_LITE_STATIC_MEMORY=1 CMSIS_NN=1 ARDUINO=1)
target_compile_options(tflm PRIVATE -w)
target_link_libraries(tflm PUBLIC cmsis-nn)

set(PUBLISHED ${CMAKE_BINARY_DIR}/published.tflite)
set(NO_PADDING ${CMAKE_BINARY_DIR}/no_padding.tflite)
set(CONVERTED ${CMAKE_CURRENT_LIST_DIR}/../person_detect_224.tflite)
file(DOWNLOAD
    https://raw.githubusercontent.com/harvard-edge/Wake_Vision/241fca74e10f5c71a18faed7821d81eb16601654/model_zoo/wv_quality_mobilenetv2.tflite
    ${PUBLISHED} EXPECTED_HASH SHA256=865e1b04e0c8fadb7c2f21cf6911fb100467aac638f0b4815008ff84c41d6bd1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS fold_padding.py)
execute_process(COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/fold_padding.py
    ${PUBLISHED} ${NO_PADDING} COMMAND_ERROR_IS_FATAL ANY)

set(RUNS)
foreach(MODEL PUBLISHED NO_PADDING CONVERTED)
    string(TOLOWER ${MODEL} NAME)
    add_executable(${NAME} main.cpp ../data.S)
    set_target_properties(${NAME} PROPERTIES SUFFIX .elf LINK_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/mps2_an505.ld)
    # The assembler finds the photos here; it reads the model by its full path.
    target_include_directories(${NAME} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/..)
    target_compile_definitions(${NAME} PRIVATE MODEL="${${MODEL}}" MODEL_NAME="${NAME}")
    target_link_libraries(${NAME} tflm)
    target_link_options(${NAME} PRIVATE -T${CMAKE_CURRENT_LIST_DIR}/mps2_an505.ld --specs=rdimon.specs
        -nostartfiles -Wl,--gc-sections -Wl,--defsym=RAM_KB=${RAM_KB})
    list(APPEND RUNS COMMAND ${QEMU} -M mps2-an505 -display none -serial none -monitor none
        -semihosting -kernel $<TARGET_FILE:${NAME}> || ${CMAKE_COMMAND} -E true)
endforeach()
# Rebuilt when a model or the photos change.
set_source_files_properties(../data.S PROPERTIES OBJECT_DEPENDS
    "${PUBLISHED};${NO_PADDING};${CONVERTED};${CMAKE_CURRENT_LIST_DIR}/../photos.yuv")
add_custom_target(run ${RUNS} DEPENDS published no_padding converted USES_TERMINAL VERBATIM)
