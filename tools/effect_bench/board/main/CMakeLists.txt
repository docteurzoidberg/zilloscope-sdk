# src/: the bench and the effects' sources, copied there by tools/bench_effects.py with the core's headers; their list
# (BENCH_SOURCES) written by it in sources.cmake, rather than a file(GLOB): CMake follows the included file, so a new
# effect is built without a stale configuration (ESP-IDF also reads this file in script mode: no CONFIGURE_DEPENDS).
include(${CMAKE_CURRENT_LIST_DIR}/sources.cmake)
idf_component_register(SRCS "board_main.cpp" ${BENCH_SOURCES} INCLUDE_DIRS "." "../src" PRIV_REQUIRES esp_timer)
# As the displays' firmware: C++20 of ESPHome, no fused multiply-add (the zilloscope component's flag)
target_compile_options(${COMPONENT_LIB} PRIVATE -std=gnu++20 -ffp-contract=off)
