// The layout: link groups, world sizes, what each screen shows, hidden space, and patterns crossing from screen to
// screen on the laptop's own layout (eDP-1 2560 x 1440, DP-2 and HDMI-A-1 1920 x 1080 beside it, tops aligned).
#include "Layout.h"
#include "Pattern.h"
#include "World.h"

#include <QtTest>
#include <functional>

using namespace rinne;

namespace {

const std::vector<ScreenRect> Laptop = {
    {"eDP-1", 0, 0, 2560, 1440},
    {"DP-2", 2560, 0, 1920, 1080},
    {"HDMI-A-1", 4480, 0, 1920, 1080},
};

const ViewPlan &view(const LayoutPlan &plan, const std::string &screen)
{
    for (const ViewPlan &v : plan.views)
        if (v.screen == screen)
            return v;
    qFatal("no view for %s", screen.c_str());
}

bool shows(const ViewPlan &v, int x, int y)
{
    return x >= v.cellX && x < v.cellX + v.cols && y >= v.cellY && y < v.cellY + v.rows;
}

// every live cell passes `where`, and there is at least one
bool allCells(const World &w, const std::function<bool(int, int)> &where)
{
    int n = 0;
    for (int y = 0; y < w.height(); ++y)
        for (int x = 0; x < w.width(); ++x)
            if (w.alive(x, y)) {
                if (!where(x, y))
                    return false;
                ++n;
            }
    return n > 0;
}

Pattern rle(const char *text)
{
    Pattern p;
    if (!readRle(text, p))
        qFatal("bad RLE in a test");
    return p;
}

// heads right (the plain lightweight spaceship heads left)
Pattern lwssRight()
{
    return rle("x = 5, y = 4\nbo2bo$o4b$o3bo$4o!").transformed(4);
}

const char *GliderDownRight = "x = 3, y = 3\nbo$2bo$3o!";

} // namespace

class TestLayout : public QObject {
    Q_OBJECT

private slots:
    void laptopAtEightPixels()
    {
        const LayoutPlan plan = planLayout(Laptop, 8, {});
        QCOMPARE(plan.groups.size(), size_t(1));
        const GroupPlan &g = plan.groups[0];
        QCOMPARE(g.width, 800);
        QCOMPARE(g.height, 180);
        QCOMPARE(g.screens.size(), size_t(3));
        const ViewPlan &e = view(plan, "eDP-1"), &d = view(plan, "DP-2"), &h = view(plan, "HDMI-A-1");
        QCOMPARE(e.cellX, 0);
        QCOMPARE(e.cols, 320);
        QCOMPARE(e.rows, 180);
        QCOMPARE(d.cellX, 320);
        QCOMPARE(d.cols, 240);
        QCOMPARE(d.rows, 135);
        QCOMPARE(h.cellX, 560);
        QCOMPARE(h.cols, 240);
        QCOMPARE(d.offsetX, 0);
        QCOMPARE(d.offsetY, 0);
    }

    // Tiles of 32: the last tile row (cells 160..179) is seen on eDP-1 only, the strip under the two smaller screens
    // is hidden space.
    void hiddenSpaceUnderTheSmallerScreens()
    {
        const GroupPlan g = planLayout(Laptop, 8, {}).groups[0];
        const int tx = (g.width + World::Tile - 1) / World::Tile;
        QCOMPARE(tx, 25);
        QCOMPARE(int(g.visibleTiles.size()), 25 * 6);
        for (int x = 0; x < tx; ++x) {
            QCOMPARE(int(g.visibleTiles[size_t(4) * tx + x]), 1);           // rows 128..159: every screen shows some
            QCOMPARE(int(g.visibleTiles[size_t(5) * tx + x]), x < 10 ? 1 : 0);   // rows 160..179: eDP-1's columns only
        }
    }

    // 2560 / 12 is not whole: cell 213 lies across the seam, 4 px on eDP-1 and 8 px on DP-2.
    void aCellCutByASeam()
    {
        const LayoutPlan plan = planLayout(Laptop, 12, {});
        const ViewPlan &e = view(plan, "eDP-1"), &d = view(plan, "DP-2");
        QCOMPARE(e.cols, 214);
        QCOMPARE(d.cellX, 213);
        QCOMPARE(d.offsetX, -4);
        QCOMPARE(plan.groups[0].width, 534);   // ceil(6400 / 12)
    }

    void aScreenWithAWorldOfItsOwn()
    {
        const LayoutPlan plan = planLayout(Laptop, 8, {"HDMI-A-1"});
        QCOMPARE(plan.groups.size(), size_t(2));
        QCOMPARE(plan.groups[0].width, 560);   // eDP-1 and DP-2
        QCOMPARE(plan.groups[1].width, 240);
        QCOMPARE(plan.groups[1].height, 135);
        const ViewPlan &h = view(plan, "HDMI-A-1");
        QCOMPARE(h.group, 1);
        QCOMPARE(h.cellX, 0);
        QVERIFY(planLayout({}, 8, {}).groups.empty());
    }

    void aSpaceshipCrossesFromEdpToDp2()
    {
        const LayoutPlan plan = planLayout(Laptop, 8, {});
        World w(plan.groups[0].width, plan.groups[0].height);
        w.stamp(lwssRight(), 312, 50);
        QVERIFY(allCells(w, [&](int x, int y) { return shows(view(plan, "eDP-1"), x, y); }));
        for (int i = 0; i < 40; ++i)   // 20 cells to the right
            w.step();
        QVERIFY(allCells(w, [&](int x, int y) { return shows(view(plan, "DP-2"), x, y); }));
    }

    void aGliderCrossesTheHiddenStripAndComesBackOnTop()
    {
        const LayoutPlan plan = planLayout(Laptop, 8, {});
        const ViewPlan &d = view(plan, "DP-2");
        World w(plan.groups[0].width, plan.groups[0].height);
        w.stamp(rle(GliderDownRight), 400, 120);
        for (int i = 0; i < 4 * 25; ++i)   // 25 rows down: rows 145..147, under DP-2
            w.step();
        QVERIFY(allCells(w, [&](int x, int y) {
            return x >= d.cellX && x < d.cellX + d.cols && y >= d.rows;   // under DP-2, seen by no screen
        }));
        for (int i = 0; i < 4 * 50; ++i)   // 50 more: past row 179, round to the top
            w.step();
        QVERIFY(allCells(w, [&](int x, int y) { return shows(d, x, y) && y < 20; }));
    }

    void aSpaceshipLeavingHdmiComesBackOnEdp()
    {
        const LayoutPlan plan = planLayout(Laptop, 8, {});
        World w(plan.groups[0].width, plan.groups[0].height);
        w.stamp(lwssRight(), 790, 60);
        for (int i = 0; i < 40; ++i)
            w.step();
        QVERIFY(allCells(w, [&](int x, int y) { return shows(view(plan, "eDP-1"), x, y) && x < 30; }));
    }
};

QTEST_GUILESS_MAIN(TestLayout)
#include "tst_layout.moc"
