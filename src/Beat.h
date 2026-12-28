#pragma once

#include <cstdint>
#include <vector>

namespace rinne {

// The bass hits in the music visualiser's bars (cava's: lowest first, 0 .. 1, about 60 times a second). A hit is a quick
// rise of the lowest ones, whatever they were at before: a kick over a held bass is one, a swell is not.
class Beat {
public:
    bool hear(const double *bars, int count, int64_t ms);   // the bars at that time; true when a hit just came

private:
    struct Level {
        int64_t ms;
        double level;
    };
    std::vector<Level> m_last;
    int64_t m_next = 0;   // no hit before then
};

} // namespace rinne
