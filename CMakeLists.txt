# Builds the shared Zilloscope logic: every component source except the ESPHome bindings (*_esphome.*), natively
# for the tests (tools/run-tests.sh) and to WebAssembly for the simulator and the card mirrors (tools/build-wasm.sh).
# Project components (projects/*/esphome/components/) join the build with the controller (step S2 of the plan).
cmake_minimum_required(VERSION 3.20)
project(zilloscope CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

file(GLOB ZS_LOGIC_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/components/*/*.cpp)
list(FILTER ZS_LOGIC_SOURCES EXCLUDE REGEX ".*_esphome\\.cpp$")

add_library(zs_logic STATIC ${ZS_LOGIC_SOURCES})
# No fused multiply-add: the device, the simulator and the mirrors must compute the same floats.
target_compile_options(zs_logic PRIVATE -Wall -Wextra -Wno-unused-parameter -fno-exceptions -fno-rtti -ffp-contract=off)

if(NOT EMSCRIPTEN)
  # Native tests of the shared code (tools/run-tests.sh).
  add_executable(zs_e131_test tests/e131_test.cpp)
  target_link_libraries(zs_e131_test PRIVATE zs_logic)
  target_compile_options(zs_e131_test PRIVATE -Wall -Wextra -Werror)
endif()
