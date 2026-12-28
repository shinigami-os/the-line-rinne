#pragma once

#include "Pattern.h"
#include "Rule.h"

namespace rinne {

// Whether the live cells of a pattern come back together somewhere else, again and again, under a rule. Periods up to 16;
// (dx, dy) is how far it goes in one.
bool travels(const Pattern &p, const Rule &rule, int *dx = nullptr, int *dy = nullptr);

// The smallest spaceship known here under a rule, heading down, or down and to the right: Life's glider, the ones of
// Morley, 2x2 and Day & Night, or two cells side by side with two dying ones behind. A single cell when one neighbour is
// enough for a birth (it bursts). Empty when none of them travels.
Pattern shipOf(const Rule &rule);

} // namespace rinne
