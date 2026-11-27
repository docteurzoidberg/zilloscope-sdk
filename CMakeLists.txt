# Builds the shared Zilloscope logic: every component source except the ESPHome bindings (*_esphome.*), natively
# for the tests (tools/run-tests.sh) and to WebAssembly for the simulator and the card mirrors (tools/build-wasm.sh).
cmake_minimum_required(VERSION 3.20)
project(zilloscope CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

file(GLOB ZS_LOGIC_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/components/*/*.cpp)
list(FILTER ZS_LOGIC_SOURCES EXCLUDE REGEX ".*_esphome\\.cpp$")

add_library(zs_logic STATIC ${ZS_LOGIC_SOURCES})
# No fused multiply-add: the device, the simulator and the mirrors must compute the same floats.
target_compile_options(zs_logic PRIVATE -Wall -Wextra -Wno-unused-parameter -fno-exceptions -fno-rtti -ffp-contract=off)

# Components of the projects (projects/*/esphome/components/), built against the core. ESPHome puts every component
# side by side, so they include the core as "../zilloscope/..."; the include directory below resolves the same paths
# in the repository.
file(GLOB ZS_PROJECT_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/projects/*/esphome/components/*/*.cpp)
list(FILTER ZS_PROJECT_SOURCES EXCLUDE REGEX ".*_esphome\\.cpp$")
if(ZS_PROJECT_SOURCES)
  add_library(zs_projects STATIC ${ZS_PROJECT_SOURCES})
  target_include_directories(zs_projects PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/components/zilloscope)
  target_link_libraries(zs_projects PUBLIC zs_logic)
  target_compile_options(zs_projects PRIVATE -Wall -Wextra -Wno-unused-parameter -Werror -fno-exceptions -fno-rtti
                                             -ffp-contract=off)
endif()

if(NOT EMSCRIPTEN)
  # Native tests of the shared code (tools/run-tests.sh).
  foreach(test e131 controller stream_mode)
    add_executable(zs_${test}_test tests/${test}_test.cpp)
    target_link_libraries(zs_${test}_test PRIVATE zs_logic)
    target_compile_options(zs_${test}_test PRIVATE -Wall -Wextra -Wno-unused-parameter -Werror -ffp-contract=off)
  endforeach()
endif()
