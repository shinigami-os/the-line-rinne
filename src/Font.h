#pragma once

#include "Pattern.h"

#include <string>

namespace rinne {

// Text drawn in cells with Rinne's own small font (5 x 7, capitals, digits and a few signs; small letters are drawn as
// capitals, anything else is skipped). Two styles:
//   Sign     each font pixel is a 2 x 2 block, blocks 4 cells apart: a dead cell never touches two blocks, so it never
//            has 3 live neighbours, and every live cell keeps exactly 3: the text is a still life, whatever it says
//   Burning  each font pixel is a solid square of `scale` cells: the letters burst into life at the first generation
// A new line in the text starts a new line of letters.
enum class TextStyle { Sign, Burning };

Pattern textPattern(const std::string &text, TextStyle style, int scale = 1);

// The characters the font draws.
std::string fontCharacters();

} // namespace rinne
