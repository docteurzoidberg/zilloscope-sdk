#pragma once
// The check of a stateless effect, for the tests of the components: a frame drawn alone, at any time, is the one drawn
// after all the frames before it. One instance draws every step for three minutes, and at chosen steps a fresh one
// draws that frame alone; then single frames, up to 30 days after the start, on both. Every instance starts from the
// same seed.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>

#include "../components/zilloscope/effect.h"

namespace zilloscope_test {

class StatelessCheck {
 public:
  StatelessCheck(int w, int h) : w_(w), h_(h) {}
  // make: gives a new instance of the effect; min_lit: more channels than that are lit after 100 hours.
  template<typename Make> void operator()(const std::string &name, int min_lit, Make make) {
    auto running = make();
    zilloscope::Canvas a(w_, h_), b(w_, h_);
    zilloscope::Rng rng = begin_(running, a);
    int frames = 0, different = 0, lit = 0;
    auto compare = [&](uint64_t now_ms) {
      auto alone = make();
      zilloscope::Rng its_rng = begin_(alone, b);
      alone.render(b, now_ms, 33, its_rng);
      frames++;
      different += !std::equal(a.data(), a.data() + w_ * h_ * 3, b.data());
    };
    for (uint32_t step = 0; step < 30 * 180; step++) {
      const uint64_t now_ms = step * 1000 / 30;
      running.render(a, now_ms, 33, rng);
      if (step % 97 == 0)
        compare(now_ms);
    }
    for (uint64_t now_ms : {3600000u, 36000000u, 360000000u, 2592000000u}) {
      running.render(a, now_ms, 33, rng);
      compare(now_ms);
      if (now_ms == 360000000u)
        lit = int(std::count_if(a.data(), a.data() + w_ * h_ * 3, [](uint8_t v) { return v > 0; }));
    }
    if (different != 0)
      fail_(name + ": " + std::to_string(different) + " of " + std::to_string(frames) + " frames differ drawn alone");
    if (lit <= min_lit)
      fail_(name + ": " + std::to_string(lit) + " lit channels after 100 hours");
    std::printf("%s: %d frames drawn alone\n", name.c_str(), frames);
  }
  int failures() const { return failures_; }

 private:
  template<typename Effect> static zilloscope::Rng begin_(Effect &effect, zilloscope::Canvas &canvas) {
    zilloscope::Rng rng(20261225);
    effect.start(canvas, rng);
    return rng;
  }
  void fail_(const std::string &what) {
    failures_++;
    std::printf("FAIL %s\n", what.c_str());
  }
  int w_, h_, failures_{0};
};

}  // namespace zilloscope_test
