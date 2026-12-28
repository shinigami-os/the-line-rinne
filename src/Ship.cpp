#include "Ship.h"

#include "World.h"

#include <algorithm>

namespace rinne {

namespace {

// The live cells of a world, cut to their box, and where the box is.
struct Live {
    int x = 0;
    int y = 0;
    Pattern cells;
};

Live live(const World &w)
{
    Pattern all = w.toPattern();
    Live out {all.width, all.height, {}};
    for (int y = 0; y < all.height; ++y) {
        for (int x = 0; x < all.width; ++x) {
            uint8_t &cell = all.cells[size_t(y) * all.width + x];
            cell = cell == 1;
            if (cell) {
                out.x = std::min(out.x, x);
                out.y = std::min(out.y, y);
            }
        }
    }
    out.cells = all.trimmed();
    return out;
}

} // namespace

bool travels(const Pattern &p, const Rule &rule, int *dx, int *dy)
{
    // long enough for its first dying cells to be gone and what is behind it to be empty again, in a world it does not
    // come round
    const int enough = rule.states + 40;
    const int side = 2 * enough + 2 * std::max(p.width, p.height) + 8;
    World w(side, side);
    w.setRule(rule);
    w.stamp(p, side / 2, side / 2);
    const Live start = live(w);
    for (int period = 1; period <= 16; ++period) {
        w.step();
        const Live now = live(w);
        if (!now.cells.sameCells(start.cells) || (now.x == start.x && now.y == start.y))
            continue;
        const int mx = now.x - start.x, my = now.y - start.y, times = enough / period;
        for (int g = period; g < period * times; ++g)
            w.step();
        const Live end = live(w);
        if (dx)
            *dx = mx;
        if (dy)
            *dy = my;
        return end.cells.sameCells(start.cells) && end.x == start.x + mx * times && end.y == start.y + my * times;
    }
    return false;
}

Pattern shipOf(const Rule &rule)
{
    if (rule.birth & 1u << 1)
        return Pattern::line(1);
    for (const char *rle : {
             "x = 3, y = 3\nbo$2bo$3o!",                    // Life, HighLife
             "x = 2, y = 2, rule = /2/3\n2B$2A!",           // Brian's Brain, Star Wars, and every B2 one like them
             "x = 4, y = 4\n2bo$3bo$obo$bo!",               // Morley
             "x = 5, y = 4\nbo$2bobo2$3o!",                 // 2x2
             "x = 5, y = 5\n2bo$b3o$5o$2bo$b3o!",           // Day & Night
         }) {
        Pattern p;
        if (readRle(rle, p) && travels(p, rule))
            return p;
    }
    return {};
}

} // namespace rinne
