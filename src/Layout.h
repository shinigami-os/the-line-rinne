#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace rinne {

// A screen where the compositor lays it out (logical pixels).
struct ScreenRect {
    std::string name;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

// One world: the screens it spans, the top-left of their bounding box (logical px) and its size in cells. The cells no
// screen shows (under a smaller screen, in a gap between screens) are hidden space: they live like the others.
struct GroupPlan {
    std::vector<std::string> screens;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    std::vector<uint8_t> visibleTiles;   // per World tile: 1 when some screen of the group shows part of it
};

// What a screen shows of its world: the cells from (cellX, cellY), cols x rows of them (the first and last ones may be
// cut by the screen's edges), and where cell (cellX, cellY) starts relative to the screen's top-left, in logical px
// (0 or less: a cell cut by the edge starts before it).
struct ViewPlan {
    std::string screen;
    int group = 0;
    int cellX = 0;
    int cellY = 0;
    int cols = 0;
    int rows = 0;
    int offsetX = 0;
    int offsetY = 0;
};

struct LayoutPlan {
    std::vector<GroupPlan> groups;
    std::vector<ViewPlan> views;
};

// The linked screens make one world, first in `groups`; each screen named in `ownWorld` gets a world of its own, in
// the order of `screens`. `cell` is the cell size in logical px.
LayoutPlan planLayout(const std::vector<ScreenRect> &screens, int cell, const std::vector<std::string> &ownWorld);

} // namespace rinne
