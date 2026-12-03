# src/: the bench and the effects' sources, copied there by tools/bench_effects.py with the core's headers.
file(GLOB_RECURSE BENCH_SOURCES ${CMAKE_CURRENT_LIST_DIR}/../src/*.cpp)
idf_component_register(SRCS "esp32_main.cpp" ${BENCH_SOURCES} INCLUDE_DIRS "." "../src" PRIV_REQUIRES esp_timer)
# As the displays' firmware: C++20 of ESPHome, no fused multiply-add (the zilloscope component's flag)
target_compile_options(${COMPONENT_LIB} PRIVATE -std=gnu++20 -ffp-contract=off)
