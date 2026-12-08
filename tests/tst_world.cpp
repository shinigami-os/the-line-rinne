// The world: rules, the classic patterns, the torus, tiles against no tiles, display bytes, edits and undo, hashes,
// and the settle detector.
#include "Pattern.h"
#include "Settle.h"
#include "World.h"

#include <QtTest>
#include <cstring>
#include <set>
#include <utility>

using namespace rinne;

namespace {

using Cells = std::set<std::pair<int, int>>;

Pattern rle(const char *text)
{
    Pattern p;
    if (!readRle(text, p))
        qFatal("bad RLE in a test: %s", text);
    return p;
}

const char *Glider = "x = 3, y = 3\nbo$2bo$3o!";   // heads down and right
const char *Lwss = "x = 5, y = 4\nbo2bo$o4b$o3bo$4o!";
const char *Blinker = "x = 3, y = 1\n3o!";
const char *Block = "x = 2, y = 2\n2o$2o!";

Cells live(const World &w)
{
    Cells c;
    for (int y = 0; y < w.height(); ++y)
        for (int x = 0; x < w.width(); ++x)
            if (w.alive(x, y))
                c.insert({x, y});
    return c;
}

Cells shifted(const Cells &c, int dx, int dy, int width, int height)
{
    Cells out;
    for (const auto &[x, y] : c)
        out.insert({((x + dx) % width + width) % width, ((y + dy) % height + height) % height});
    return out;
}

} // namespace

class TestWorld : public QObject {
    Q_OBJECT

private slots:
    void ruleParse()
    {
        Rule r;
        QVERIFY(Rule::parse("B3/S23", r));
        QVERIFY(r == Rule::conway());
        QVERIFY(Rule::parse("b36/s23", r));
        QCOMPARE(r.text(), std::string("B36/S23"));
        QVERIFY(Rule::parse("B3S23", r));
        QVERIFY(Rule::parse("B2/S", r));
        QCOMPARE(r.text(), std::string("B2/S"));
        QVERIFY(!Rule::parse("S23/B3", r));
        QVERIFY(!Rule::parse("B9/S23", r));
        QVERIFY(!Rule::parse("B3/S23x", r));
        QVERIFY(!Rule::parse("", r));
    }

    void blinkerHasPeriodTwo()
    {
        World w(10, 10);
        w.stamp(rle(Blinker), 3, 4);
        const Cells start = live(w);
        w.step();
        QVERIFY(live(w) != start);
        QCOMPARE(live(w).size(), size_t(3));
        w.step();
        QCOMPARE(live(w), start);
    }

    void blockStaysStill()
    {
        World w(10, 10);
        w.stamp(rle(Block), 4, 4);
        const Cells start = live(w);
        for (int i = 0; i < 5; ++i)
            w.step();
        QCOMPARE(live(w), start);
    }

    void gliderMovesAndWrapsAround()
    {
        World w(20, 20);
        w.stamp(rle(Glider), 2, 3);
        const Cells start = live(w);
        for (int i = 0; i < 4; ++i)
            w.step();
        QCOMPARE(live(w), shifted(start, 1, 1, 20, 20));
        for (int i = 4; i < 80; ++i)
            w.step();
        QCOMPARE(live(w), start);   // 20 cells down and right on a 20 x 20 torus: home again
    }

    void lightweightSpaceshipMovesTwoCellsInFour()
    {
        World w(30, 15);
        w.stamp(rle(Lwss), 12, 5);
        const Cells start = live(w);
        for (int i = 0; i < 4; ++i)
            w.step();
        const Cells now = live(w);
        QVERIFY(now == shifted(start, 2, 0, 30, 15) || now == shifted(start, -2, 0, 30, 15));
    }

    void seedsKeepsNoCell()
    {
        World w(40, 30);
        Rule seeds;
        QVERIFY(Rule::parse("B2/S", seeds));
        w.setRule(seeds);
        w.soup(0.3, 5);
        const Cells before = live(w);
        w.step();
        for (const auto &[x, y] : before)
            QVERIFY(!w.alive(x, y));
    }

    // Partial tiles on purpose (100 x 70 is not a multiple of 32), and long enough for parts of the soup to settle.
    void tilesGiveTheSameWorldAsNoTiles()
    {
        World a(100, 70), b(100, 70);
        b.setTiles(false);
        for (World *w : {&a, &b}) {
            w->setTrail(3);
            w->soup(0.35, 42);
        }
        for (int g = 1; g <= 1000; ++g) {
            a.step();
            b.step();
            if (g % 50 == 0) {
                QCOMPARE(a.toPattern().cells, b.toPattern().cells);
                QVERIFY(std::memcmp(a.display(), b.display(), 100 * 70) == 0);
            }
        }
    }

    void displayBytes()
    {
        World w(12, 12);
        w.setTrail(3);
        w.set(2, 2, true);
        QCOMPARE(int(w.display()[2 * 12 + 2]), int(World::Alive));
        w.step();   // a lone cell dies: its trail counts the generations since
        for (int expected : {1, 2, 3, 0}) {
            QCOMPARE(int(w.display()[2 * 12 + 2]), expected);
            w.step();
        }
        // three cells of a block: the fourth is born, then everything is simply alive
        w.set(6, 6, true);
        w.set(7, 6, true);
        w.set(6, 7, true);
        w.step();
        QCOMPARE(int(w.display()[7 * 12 + 7]), int(World::Born));
        QCOMPARE(int(w.display()[6 * 12 + 6]), int(World::Alive));
        w.step();
        QCOMPARE(int(w.display()[7 * 12 + 7]), int(World::Alive));
    }

    void tileVersionsFollowChanges()
    {
        World w(96, 64);   // 3 x 2 tiles
        const uint64_t before = w.version();
        w.set(40, 40, true);   // tile (1, 1)
        QVERIFY(w.tileVersion(1, 1) > before);
        QVERIFY(w.tileVersion(0, 0) <= before);
        const uint64_t v = w.tileVersion(1, 1);
        w.step();   // the lone cell dies: its tile changes again, the far tile stays
        QVERIFY(w.tileVersion(1, 1) > v);
        QVERIFY(w.tileVersion(0, 0) <= before);
    }

    void strokeLeavesNoGap()
    {
        World w(40, 40);
        w.stroke(0, 0, 17, 5, true);
        QCOMPARE(w.population(), 18);
        for (int x = 0; x <= 17; ++x) {
            int n = 0;
            for (int y = 0; y < 40; ++y)
                n += w.alive(x, y);
            QCOMPARE(n, 1);
        }
        w.stroke(39, 0, 39, 39, true);   // a whole column
        QCOMPARE(w.population(), 18 + 40);
    }

    void stampOverwriteAndAdd()
    {
        World w(20, 20);
        w.stroke(0, 1, 5, 1, true);   // a row the glider's rectangle covers
        World add = w;
        w.stamp(rle(Glider), 0, 0, World::Stamp::Overwrite);
        QCOMPARE(w.population(), 5 + 3);   // the glider, and what is left of the row outside its 3 columns
        add.stamp(rle(Glider), 0, 0, World::Stamp::Add);
        QVERIFY(add.alive(0, 1) && add.alive(1, 1));   // kept under the glider's dead cells
        QCOMPARE(add.population(), 6 + 4);   // the row, and the glider's cells not already on it
    }

    void undoAndRedo()
    {
        World w(30, 30);
        w.stroke(0, 0, 9, 0, true);
        const Cells afterStroke = live(w);
        w.stamp(rle(Glider), 10, 10);
        QVERIFY(w.undo());
        QCOMPARE(live(w), afterStroke);
        QVERIFY(w.undo());
        QVERIFY(live(w).empty());
        QVERIFY(!w.undo());
        QVERIFY(w.redo());
        QCOMPARE(live(w), afterStroke);
        w.set(20, 20, true);   // a new edit drops what could be redone
        QVERIFY(!w.canRedo());
    }

    void undoKeepsTheLastSteps()
    {
        World w(100, 10);
        for (int i = 0; i < World::UndoSteps + 6; ++i)
            w.set(i, 0, true);
        int undone = 0;
        while (w.undo())
            ++undone;
        QCOMPARE(undone, World::UndoSteps);
        QCOMPARE(w.population(), 6);
    }

    void groupedEditsUndoTogether()
    {
        World w(20, 20);
        w.beginEdit();
        w.set(1, 1, true);
        w.set(2, 2, true);
        w.endEdit();
        QVERIFY(w.undo());
        QCOMPARE(w.population(), 0);
    }

    void hashFollowsTheCells()
    {
        World a(64, 64), b(64, 64);
        a.stamp(rle(Blinker), 10, 10);
        b.stamp(rle(Blinker), 10, 10);
        QCOMPARE(a.hash(), b.hash());
        const uint64_t h0 = a.hash();
        a.step();
        const uint64_t h1 = a.hash();
        a.step();
        QCOMPARE(a.hash(), h0);
        QVERIFY(h1 != h0);
        b.set(40, 40, true);
        QVERIFY(b.hash() != h0);
    }

    void visibleHashIgnoresHiddenTiles()
    {
        World w(96, 64);   // tiles 3 x 2
        w.setVisibleTiles({1, 0, 0, 0, 0, 0});
        const uint64_t all = w.hash(), seen = w.visibleHash();
        w.set(80, 50, true);   // tile (2, 1): hidden
        QCOMPARE(w.visibleHash(), seen);
        QVERIFY(w.hash() != all);
        w.set(5, 5, true);     // tile (0, 0): seen
        QVERIFY(w.visibleHash() != seen);
    }

    void settleFindsPeriods()
    {
        struct Case {
            const char *name;
            Pattern pattern;
            int period;
            int within;
        };
        const Case cases[] = {
            {"block", rle(Block), 1, 10},
            {"blinker", rle(Blinker), 2, 10},
            {"line of 10, a pentadecathlon", Pattern::line(10), 15, 200},
        };
        for (const Case &c : cases) {
            World w(64, 64);
            w.stamp(c.pattern, 27, 30);
            Settle s;
            int found = 0;
            for (int g = 0; g < c.within && found == 0; ++g) {
                w.step();
                found = s.feed(w.generation(), w.hash());
            }
            QVERIFY2(found == c.period, c.name);
        }
    }

    // Three screens at 8 px: a glider needs 4 * lcm(800, 180) = 28,800 generations to come home, far past the window.
    void settleNeverClaimsALoneGlider()
    {
        World w(800, 180);
        w.stamp(rle(Glider), 100, 50);
        Settle s;
        for (int g = 0; g < 2500; ++g) {
            w.step();
            QCOMPARE(s.feed(w.generation(), w.hash()), 0);
        }
    }

    void settleNeedsAWholeRepeat()
    {
        Settle s;
        // 1 2 3 1 then 4: a one-off match (a collision) is dropped
        const uint64_t once[] = {1, 2, 3, 1, 4, 5, 6, 7};
        for (uint64_t g = 0; g < 8; ++g)
            QCOMPARE(s.feed(g, once[g]), 0);
        s.reset();
        // 7 8 7 8 7: confirmed once a whole period has repeated again
        const uint64_t cycle[] = {7, 8, 7, 8, 7};
        int found = 0;
        for (uint64_t g = 0; g < 5; ++g)
            found = s.feed(g, cycle[g]);
        QCOMPARE(found, 2);
        // a gap in the generations starts over
        QCOMPARE(s.feed(10, 7), 0);
    }

    void copyFromKeepsTheOverlap()
    {
        World a(10, 10);
        a.set(0, 0, true);
        a.set(9, 9, true);
        a.set(4, 5, true);
        a.setGeneration(77);
        World b(12, 8);
        b.set(11, 0, true);   // dropped: the copy replaces everything
        b.copyFrom(a, 2, -1);
        QCOMPARE(live(b), (Cells {{6, 4}}));   // (0, 0) lands at y = -1, (9, 9) at (11, 8): both outside
        QCOMPARE(b.generation(), uint64_t(77));
        QVERIFY(!b.canUndo());
    }
};

QTEST_GUILESS_MAIN(TestWorld)
#include "tst_world.moc"
