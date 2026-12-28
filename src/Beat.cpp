#include "Beat.h"

#include <algorithm>

namespace rinne {

namespace {

// Set on what cava makes of drums, of a held bass under them, of a swell and of speech (tests/tst_beat.cpp). It takes
// about 100 ms to show a kick, so a hit is told on the way up: waiting for the top would be seen as late.
constexpr double Rise = 0.06;
constexpr int64_t Within = 80;    // ms
constexpr int64_t Apart = 220;    // ms, from a hit to the next

} // namespace

bool Beat::hear(const double *bars, int count, int64_t ms)
{
    // the lowest 10 of 64: up to about 100 Hz
    const int low = std::min(count, std::max(1, count * 10 / 64));
    double level = 0;
    for (int i = 0; i < low; ++i)
        level += bars[i] / low;
    std::erase_if(m_last, [ms](const Level &l) { return ms - l.ms > Within; });
    m_last.push_back({ms, level});
    const double from = std::min_element(m_last.begin(), m_last.end(),
        [](const Level &a, const Level &b) { return a.level < b.level; })->level;
    if (ms < m_next || level - from < Rise)
        return false;
    m_next = ms + Apart;
    return true;
}

} // namespace rinne
