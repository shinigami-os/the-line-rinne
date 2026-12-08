#include "Layout.h"

#include "World.h"

#include <algorithm>
#include <climits>

namespace rinne {

namespace {

int floorDiv(int a, int b)
{
    return a >= 0 ? a / b : -((-a + b - 1) / b);
}

int ceilDiv(int a, int b)
{
    return -floorDiv(-a, b);
}

void addGroup(LayoutPlan &plan, const std::vector<const ScreenRect *> &screens, int cell)
{
    if (screens.empty())
        return;
    int x0 = INT_MAX, y0 = INT_MAX, x1 = INT_MIN, y1 = INT_MIN;
    for (const ScreenRect *s : screens) {
        x0 = std::min(x0, s->x);
        y0 = std::min(y0, s->y);
        x1 = std::max(x1, s->x + s->width);
        y1 = std::max(y1, s->y + s->height);
    }
    GroupPlan g;
    g.x = x0;
    g.y = y0;
    g.width = std::clamp(ceilDiv(x1 - x0, cell), 1, MaxSide);
    g.height = std::clamp(ceilDiv(y1 - y0, cell), 1, MaxSide);
    const int tx = (g.width + World::Tile - 1) / World::Tile, ty = (g.height + World::Tile - 1) / World::Tile;
    g.visibleTiles.assign(size_t(tx) * ty, 0);
    const int index = int(plan.groups.size());
    for (const ScreenRect *s : screens) {
        g.screens.push_back(s->name);
        ViewPlan v;
        v.screen = s->name;
        v.group = index;
        v.cellX = floorDiv(s->x - x0, cell);
        v.cellY = floorDiv(s->y - y0, cell);
        v.cols = std::min(ceilDiv(s->x + s->width - x0, cell), g.width) - v.cellX;
        v.rows = std::min(ceilDiv(s->y + s->height - y0, cell), g.height) - v.cellY;
        v.offsetX = x0 + v.cellX * cell - s->x;
        v.offsetY = y0 + v.cellY * cell - s->y;
        for (int y = v.cellY / World::Tile; y <= (v.cellY + v.rows - 1) / World::Tile; ++y)
            for (int x = v.cellX / World::Tile; x <= (v.cellX + v.cols - 1) / World::Tile; ++x)
                g.visibleTiles[size_t(y) * tx + x] = 1;
        plan.views.push_back(v);
    }
    plan.groups.push_back(std::move(g));
}

} // namespace

LayoutPlan planLayout(const std::vector<ScreenRect> &screens, int cell, const std::vector<std::string> &ownWorld)
{
    cell = std::max(1, cell);
    auto own = [&](const ScreenRect &s) { return std::find(ownWorld.begin(), ownWorld.end(), s.name) != ownWorld.end(); };
    LayoutPlan plan;
    std::vector<const ScreenRect *> linked;
    for (const ScreenRect &s : screens)
        if (s.width > 0 && s.height > 0 && !own(s))
            linked.push_back(&s);
    addGroup(plan, linked, cell);
    for (const ScreenRect &s : screens)
        if (s.width > 0 && s.height > 0 && own(s))
            addGroup(plan, {&s}, cell);
    return plan;
}

} // namespace rinne
