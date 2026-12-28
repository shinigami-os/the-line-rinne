// How long one generation takes, for the world sizes of the plan (800 x 180 = three screens at 8 px cells, 1600 x 360
// at 4 px), with tiles on and off:
//   soup      a fresh 30 % random soup, its densest and busiest generations
//   aged      the same soup 3000 generations later, what a wallpaper mostly shows
//   settled   blocks on a 4-cell pitch over the whole world: nothing ever changes
//   brain     a soup under Brian's Brain, a rule with dying states, which never settles
//   soup+     the fresh soup, its generations kept to go back over
//   aged+     the aged one, the same
// Median and 95th percentile of 500 generations, each timed alone.
//   rinne-bench lines   what a 1-cell line of each length from 2 to 80 becomes (for "The real line" of the Kira patterns)
#include "Settle.h"
#include "World.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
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

// Each length in a big empty world (so nothing wraps back onto it): how long it lives, how far it grows, what is left.
int lines()
{
    std::printf("%-6s %-28s %10s %10s\n", "length", "becomes", "most alive", "left");
    for (int n = 2; n <= 80; ++n) {
        World w(1200, 700);
        w.setTrail(0);
        w.stamp(Pattern::line(n), (w.width() - n) / 2, w.height() / 2);
        Settle settle;
        int most = n, period = 0;
        uint64_t end = 0;
        for (int g = 0; g < 6000 && w.population() > 0 && period == 0; ++g) {
            w.step();
            most = std::max(most, w.population());
            period = settle.feed(w.generation(), w.hash());
            end = w.generation();
        }
        char what[64];
        if (w.population() == 0)
            std::snprintf(what, sizeof what, "dies at %llu", static_cast<unsigned long long>(end));
        else if (period > 0)
            std::snprintf(what, sizeof what, "p%d from about %llu", period, static_cast<unsigned long long>(end - 2 * period));
        else
            std::snprintf(what, sizeof what, "still changing at %llu", static_cast<unsigned long long>(end));
        std::printf("%-6d %-28s %10d %10d\n", n, what, most, w.population());
    }
    return 0;
}

} // namespace

int main(int argc, char **argv)
{
    if (argc > 1 && std::strcmp(argv[1], "lines") == 0)
        return lines();
    const int sizes[][2] = {{800, 180}, {1600, 360}};
    std::printf("%-10s %-8s %-6s %10s %10s %12s %10s\n", "world", "case", "tiles", "median ms", "p95 ms", "ns per cell", "alive");
    for (const auto &size : sizes) {
        for (const bool tiles : {true, false}) {
            for (const char *name : {"soup", "soup+", "aged", "aged+", "settled", "brain"}) {
                World w(size[0], size[1]);
                w.setTiles(tiles);
                w.setTrail(4);
                const std::string which = name;
                if (which == "settled") {
                    blocks(w);
                    w.step();
                } else {
                    Rule brain;
                    if (which == "brain" && Rule::parse("B2/S/3", brain))
                        w.setRule(brain);
                    w.soup(0.3, 1);
                    if (which.back() == '+')
                        w.setPast(1 << 20, 300);
                    for (int i = 0; i < (which.starts_with("aged") ? 3000 : 20); ++i)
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
