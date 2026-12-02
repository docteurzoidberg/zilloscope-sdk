# Builds the shared Zilloscope logic: every component source except the ESPHome bindings (*_esphome.*), natively
# for the tests (tools/run_tests.py) and to WebAssembly for the simulator and the card mirrors (tools/build_wasm.py).
cmake_minimum_required(VERSION 3.20)
project(zilloscope CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

file(GLOB ZS_LOGIC_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/components/*/*.cpp)
list(FILTER ZS_LOGIC_SOURCES EXCLUDE REGEX ".*_esphome\\.cpp$")

add_library(zs_logic STATIC ${ZS_LOGIC_SOURCES})
# No fused multiply-add: the device, the simulator and the mirrors must compute the same floats.
target_compile_options(zs_logic PRIVATE -Wall -Wextra -Wno-unused-parameter -fno-exceptions -fno-rtti -ffp-contract=off)

# Components of the projects (projects/*/esphome/components/) and of the test project (tests/esphome/components/),
# built against the core. ESPHome puts every component
# side by side, so they include the core as "../zilloscope/..."; the include directory below resolves the same paths
# in the repository.
file(GLOB ZS_PROJECT_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/projects/*/esphome/components/*/*.cpp
     ${CMAKE_CURRENT_SOURCE_DIR}/tests/esphome/components/*/*.cpp)
list(FILTER ZS_PROJECT_SOURCES EXCLUDE REGEX ".*_esphome\\.cpp$")
if(ZS_PROJECT_SOURCES)
  add_library(zs_projects STATIC ${ZS_PROJECT_SOURCES})
  target_include_directories(zs_projects PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/components/zilloscope)
  target_link_libraries(zs_projects PUBLIC zs_logic)
  target_compile_options(zs_projects PRIVATE -Wall -Wextra -Wno-unused-parameter -Werror -fno-exceptions -fno-rtti
                                             -ffp-contract=off)
endif()

if(NOT EMSCRIPTEN)
  # Native tests of the shared code (tools/run_tests.py).
  foreach(test e131 controller stream_mode zillominee_effects web_protocol home_feature storage_feature paint paint_mode gfx)
    add_executable(zs_${test}_test tests/${test}_test.cpp)
    target_link_libraries(zs_${test}_test PRIVATE zs_projects zs_logic)
    target_include_directories(zs_${test}_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_compile_options(zs_${test}_test PRIVATE -Wall -Wextra -Wno-unused-parameter -Werror -ffp-contract=off)
  endforeach()
  # Megazillo's witness, on its generated configuration (tools/run_tests.py makes it).
  set(ZS_MEGAZILLO_CONFIG ${CMAKE_CURRENT_BINARY_DIR}/../generated/megazillo)
  if(EXISTS ${ZS_MEGAZILLO_CONFIG}/zilloscope_config.h)
    add_executable(zs_megazillo_witness_test tests/megazillo_witness_test.cpp)
    target_link_libraries(zs_megazillo_witness_test PRIVATE zs_projects zs_logic)
    target_include_directories(zs_megazillo_witness_test PRIVATE ${ZS_MEGAZILLO_CONFIG} ${CMAKE_CURRENT_SOURCE_DIR}/components
                                                                 ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_compile_options(zs_megazillo_witness_test PRIVATE -Wall -Wextra -Wno-unused-parameter -Werror -ffp-contract=off)
  endif()
endif()

if(EMSCRIPTEN)
  # For every project whose configuration was generated (tools/gen_config.py, run by tools/build_wasm.py): its
  # simulated device for the Node server (<project>_sim.mjs) and its mirror for browsers (<project>_web.mjs).
  file(GLOB ZS_API_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/sim/api/*.cpp)
  file(GLOB ZS_GENERATED CONFIGURE_DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/../generated/*/zilloscope_config.h)
  foreach(config ${ZS_GENERATED})
    get_filename_component(generated_dir ${config} DIRECTORY)
    get_filename_component(project ${generated_dir} NAME)

    add_executable(${project}_sim sim/port/sim.cpp sim/port/crypto.cpp ${ZS_API_SOURCES})
    add_executable(${project}_web sim/mirror/mirror.cpp)
    foreach(target ${project}_sim ${project}_web)
      target_include_directories(${target} PRIVATE ${generated_dir} ${CMAKE_CURRENT_SOURCE_DIR}/components)
      target_link_libraries(${target} PRIVATE zs_projects zs_logic)
      target_compile_options(${target} PRIVATE -Wall -fno-exceptions -fno-rtti -ffp-contract=off)
      set_target_properties(${target} PROPERTIES SUFFIX ".mjs")
    endforeach()
    # Fixed memory, no growth: an overflow must show up here, not on the device.
    target_link_options(${project}_sim PRIVATE
      --no-entry
      -sMODULARIZE=1
      -sEXPORT_ES6=1
      -sENVIRONMENT=node
      -sFILESYSTEM=0
      -sALLOW_MEMORY_GROWTH=0
      -sINITIAL_MEMORY=8388608
      -sSTACK_SIZE=65536
      -sSTACK_OVERFLOW_CHECK=1
      "-sEXPORTED_FUNCTIONS=['_malloc','_free']"
      "-sEXPORTED_RUNTIME_METHODS=['ccall','UTF8ToString','HEAPU8']"
    )
    # Browser mirror: one self-contained ES module (WebAssembly inlined), loaded by the page and the HA card.
    target_link_options(${project}_web PRIVATE
      --no-entry
      -sMODULARIZE=1
      -sEXPORT_ES6=1
      -sENVIRONMENT=web
      -sSINGLE_FILE=1
      -sFILESYSTEM=0
      -sALLOW_MEMORY_GROWTH=0
      -sINITIAL_MEMORY=8388608
      -sSTACK_SIZE=65536
      "-sEXPORTED_FUNCTIONS=['_malloc','_free']"
      "-sEXPORTED_RUNTIME_METHODS=['ccall','HEAPU8']"
    )
  endforeach()
endif()
