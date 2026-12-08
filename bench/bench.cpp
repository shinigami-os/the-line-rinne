// How long one generation takes, for the world sizes of the plan (800 x 180 = three screens at 8 px cells, 1600 x 360
// at 4 px), with tiles on and off:
//   soup      a fresh 30 % random soup, its densest and busiest generations
//   aged      the same soup 3000 generations later, what a wallpaper mostly shows
//   settled   blocks on a 4-cell pitch over the whole world: nothing ever changes
// Median and 95th percentile of 500 generations, each timed alone.
#include "World.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>

using namespace rinne;

namespace {

struct Timing {
    double median;
    double p95;
};

Timing measure(World &w, int generations)
{
    std::vector<double> ms;
    ms.reserve(generations);
    for (int i = 0; i < generations; ++i) {
        const auto t0 = std::chrono::steady_clock::now();
        w.step();
        const auto t1 = std::chrono::steady_clock::now();
        ms.push_back(std::chrono::duration<double, std::milli>(t1 - t0).count());
    }
    std::sort(ms.begin(), ms.end());
    return {ms[ms.size() / 2], ms[ms.size() * 95 / 100]};
}

void blocks(World &w)
{
    for (int y = 0; y + 2 <= w.height(); y += 4)
        for (int x = 0; x + 2 <= w.width(); x += 4)
            for (int dy = 0; dy < 2; ++dy)
                for (int dx = 0; dx < 2; ++dx)
                    w.set(x + dx, y + dy, true);
}

} // namespace

int main()
{
    const int sizes[][2] = {{800, 180}, {1600, 360}};
    std::printf("%-10s %-8s %-6s %10s %10s %12s %10s\n", "world", "case", "tiles", "median ms", "p95 ms", "ns per cell", "alive");
    for (const auto &size : sizes) {
        for (const bool tiles : {true, false}) {
            for (const char *name : {"soup", "aged", "settled"}) {
                World w(size[0], size[1]);
                w.setTiles(tiles);
                w.setTrail(4);
                const std::string which = name;
                if (which == "settled") {
                    blocks(w);
                    w.step();
                } else {
                    w.soup(0.3, 1);
                    for (int i = 0; i < (which == "aged" ? 3000 : 20); ++i)
                        w.step();
                }
                const Timing t = measure(w, 500);
                char label[16];
                std::snprintf(label, sizeof label, "%dx%d", size[0], size[1]);
                std::printf("%-10s %-8s %-6s %10.3f %10.3f %12.2f %10d\n", label, name, tiles ? "on" : "off", t.median, t.p95,
                    t.median * 1e6 / (double(size[0]) * size[1]), w.population());
            }
        }
    }
    return 0;
}
