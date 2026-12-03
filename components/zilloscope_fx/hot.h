#pragma once
// Included first by the source file of an effect (before any other include): its code, and the kit's inline helpers
// it uses, compiled with -O2 even in a firmware built for size (ESPHome's -Os). Measured on the ESP32: under -Os the
// helpers of the inner loops (fx::floor, std::min, wave...) stay calls, and the Zillominee's aurora took 11.9 ms per
// step; 7.6 ms with -O2, the same pixels (-ffp-contract=off still holds: no fused multiply-add, same floats).
// GCC only: the simulator and the mirrors (clang, WebAssembly) are built optimised already.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2")
#endif
