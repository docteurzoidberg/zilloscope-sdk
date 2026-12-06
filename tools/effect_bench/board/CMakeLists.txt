# The effect bench on a bare board (tools/bench_effects.py --port): a plain ESP-IDF project, built with the ESP-IDF
# ESPHome installs, with the displays' compile settings (sdkconfig.defaults, main/CMakeLists.txt).
cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(effect_bench)
