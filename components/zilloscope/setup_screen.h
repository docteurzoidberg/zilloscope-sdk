#pragma once
// The core's setup screen (setup.h): while an assistant runs, the display shows the procedure's title, its step and
// the step's instruction, and a bar of the steps along its bottom row. Drawn from the display state alone (the
// extension and the step: decision 23 of PLAN-CAPABILITIES), so that every mirror draws the same; the live values are
// the page's.
#include <cstddef>
#include <string>

#include "../zilloscope_gfx/canvas.h"

namespace zilloscope {

// Clears the canvas and draws the screen of step `step` (from 0) of `count`. The instruction is cut into lines at its
// spaces, centred; the lines that do not fit are left out.
void draw_setup(Canvas &canvas, const std::string &title, size_t step, size_t count, const std::string &instruction);

}  // namespace zilloscope
