// The world: rules, the classic patterns, the torus, tiles against no tiles, dying states against a plain
// implementation of them, display bytes, edits and undo, hashes, and the settle detector.
#include "Pattern.h"
#include "Settle.h"
#include "World.h"

#include <QtTest>
#include <cstring>
#include <set>
#include <utility>
#include <vector>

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

Rule rule(const char *text)
{
    Rule r;
    if (!Rule::parse(text, r))
        qFatal("bad rule in a test: %s", text);
    return r;
}

// One generation of a torus of states (0 empty, 1 alive, 2 .. dying), written from the rules' definition alone.
std::vector<uint8_t> plainStep(const std::vector<uint8_t> &cells, int width, int height, const Rule &r)
{
    std::vector<uint8_t> out(cells.size());
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int n = 0;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                    if (dx || dy)
                        n += cells[size_t((y + dy + height) % height) * width + (x + dx + width) % width] == 1;
            const int s = cells[size_t(y) * width + x];
            int next = 0;
            if (s == 0)
                next = (r.birth >> n) & 1;
            else if (s == 1 && ((r.survive >> n) & 1))
                next = 1;
            else
                next = (s + 1) % r.states;
            out[size_t(y) * width + x] = uint8_t(next);
        }
    }
    return out;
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
        QVERIFY(Rule::parse("23/3", r));
        QVERIFY(r == Rule::conway());
        for (const char *text : {"B2/S345/4", "b2/s345/c4", "B2/S345/G4", "B2S345C4", "345/2/4"}) {
            QVERIFY2(Rule::parse(text, r), text);
            QCOMPARE(r.text(), std::string("B2/S345/4"));
            QCOMPARE(r.states, 4);
        }
        QVERIFY(Rule::parse("/2/3", r));
        QCOMPARE(r.text(), std::string("B2/S/3"));
        QVERIFY(Rule::parse("B3/S23/2", r));
        QVERIFY(r == Rule::conway());
        for (const char *text : {"B2/S/1", "B2/S/129", "B2/S/99999999999", "B2/S/", "B2/S/C", "B2/S/x", "/2/3/4", "2", "345/2C4x"})
            QVERIFY2(!Rule::parse(text, r), text);
        QVERIFY(r == Rule::conway());   // left alone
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

    // Every rule against the plain implementation, tiles on (parts of the torus empty, and tiles cut by its edges), with
    // edits on the way.
    void dyingStatesAsDefined()
    {
        for (const char *text : {"B2/S/3", "B2/S345/4", "B34678/S234/24", "B378/S124567/4", "B2/S/128", "B3/S23", "B3/S23/8"}) {
            const Rule r = rule(text);
            const int W = 100, H = 70;
            World w(W, H);
            w.setRule(r);
            w.setTrail(3);
            w.soup(0.4, 7, 3, 4, 40, 30);
            std::vector<uint8_t> plain = w.toPattern().cells;
            for (int g = 1; g <= 200; ++g) {
                w.step();
                plain = plainStep(plain, W, H, r);
                QVERIFY2(w.toPattern().cells == plain, qPrintable(QString("%1, generation %2").arg(text).arg(g)));
                if (g % 60 == 0) {
                    w.stroke(5, 5 + g / 10, 90, 60, g % 120 == 0);
                    plain = w.toPattern().cells;
                }
            }
        }
    }

    // Two cells side by side, two dying ones behind: Brian's Brain's smallest ship, one cell a generation.
    void briansBrainShip()
    {
        World w(20, 20);
        w.setRule(rule("B2/S/3"));
        w.stamp(rle("x = 2, y = 2, rule = /2/3\n2B$2A!"), 5, 5);
        const std::vector<uint8_t> start = w.toPattern().cells;
        for (int i = 0; i < 20; ++i)
            w.step();
        QCOMPARE(w.toPattern().cells, start);   // 20 cells down a 20 cell torus: home again
        QCOMPARE(live(w), (Cells {{5, 6}, {6, 6}}));
    }

    void dyingCellsAreState()
    {
        const Rule star = rule("B2/S345/4");
        World a(64, 64), b(64, 64);
        for (World *w : {&a, &b})
            w->setRule(star);
        a.stamp(rle("x = 2, y = 1, rule = 345/2/4\nAB!"), 10, 10);
        b.stamp(rle("x = 2, y = 1, rule = 345/2/4\nAC!"), 10, 10);
        QCOMPARE(live(a), live(b));
        QVERIFY(a.hash() != b.hash());
        QVERIFY(a.visibleHash() != b.visibleHash());
        // an erased cell is empty at once, a drawn one alive; undo brings the dying one back
        const std::vector<uint8_t> before = a.toPattern().cells;
        a.stroke(9, 10, 12, 10, false);
        QCOMPARE(a.toPattern().cells, std::vector<uint8_t>(64 * 64, 0));
        QVERIFY(a.undo());
        QCOMPARE(a.toPattern().cells, before);
        a.set(11, 10, true);
        QVERIFY(a.alive(11, 10));
        QVERIFY(a.undo());
        QCOMPARE(a.toPattern().cells, before);
        QVERIFY(a.redo());
        QVERIFY(a.alive(11, 10));
        // the bytes a view draws: 1, 2, then empty; nothing repeats before
        World lone(12, 12);
        lone.setRule(star);
        lone.set(2, 2, true);
        for (int expected : {1, 2, 0}) {
            lone.step();
            QCOMPARE(int(lone.display()[2 * 12 + 2]), expected);
        }
        // a rule with fewer stages: what it does not have is empty; and a trail is no state
        World slow(12, 12);
        slow.setRule(rule("B/S/20"));
        slow.set(2, 2, true);
        for (int i = 0; i < 9; ++i)
            slow.step();
        QCOMPARE(int(slow.toPattern().cells[2 * 12 + 2]), 10);
        slow.setRule(star);
        QCOMPARE(int(slow.toPattern().cells[2 * 12 + 2]), 0);
        slow.setRule(Rule::conway());
        slow.setTrail(5);
        slow.set(2, 2, true);
        slow.step();
        QCOMPARE(int(slow.display()[2 * 12 + 2]), 1);
        QCOMPARE(int(slow.toPattern().cells[2 * 12 + 2]), 0);
    }

    // A still world of a rule with dying states repeats, an oscillator too, and a cell dying alone does not.
    void settlesWithDyingStates()
    {
        World w(64, 64);
        w.setRule(rule("B/S/20"));
        w.set(20, 20, true);
        Settle s;
        int found = 0, at = 0;
        for (int g = 1; g < 60 && found == 0; ++g) {
            w.step();
            found = s.feed(w.generation(), w.hash());
            at = g;
        }
        QCOMPARE(found, 1);
        QVERIFY(at > 19);   // not before its last stage is over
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
        QVERIFY(!w.redo());
    }

    // What nobody made by hand is not undone, even when it came in the middle of a stroke; the past has it.
    void aDropStaysOutOfTheHistory()
    {
        World w(64, 64);
        w.setPast(1000, 10);
        w.stamp(rle(Glider), 40, 40, World::Stamp::Drop);
        QCOMPARE(w.population(), 5);
        QVERIFY(!w.undo());
        w.beginEdit();
        w.stroke(2, 2, 6, 2, true);
        w.stamp(rle(Glider), 20, 20, World::Stamp::Drop);
        w.stroke(6, 2, 6, 6, true);
        w.endEdit();
        QCOMPARE(w.population(), 19);
        QVERIFY(w.undo());
        QCOMPARE(w.population(), 10);
        w.stamp(rle(Glider), 50, 10, World::Stamp::Drop);
        QVERIFY(w.redo());   // it does not end what was undone
        QCOMPARE(w.population(), 24);
        w.step();
        w.stamp(rle(Glider), 4, 50, World::Stamp::Drop);
        w.step();
        const uint64_t after = w.hash();
        QVERIFY(w.back() && w.back() && !w.back());
        QCOMPARE(w.population(), 24);
        w.step();
        w.step();
        QCOMPARE(w.hash(), after);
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

    // Back over 150 generations with edits on the way, one at a time, then forward again: every one as it was, to the
    // byte. Then on, as a world that never went back.
    void goesBackAndForward()
    {
        for (const char *text : {"B3/S23", "B2/S345/4", "B2/S2/25"}) {
            World w(100, 70), straight(100, 70);
            for (World *one : {&w, &straight}) {
                one->setRule(rule(text));
                one->setTrail(4);
                one->soup(0.3, 9);
            }
            w.setPast(1 << 20, 1000);
            using Bytes = std::vector<uint8_t>;
            auto bytes = [](const World &one) { return Bytes(one.display(), one.display() + 100 * 70); };
            std::vector<Bytes> seen {bytes(w)};
            for (int g = 1; g <= 150; ++g) {
                for (World *one : {&w, &straight}) {
                    one->step();
                    if (g % 40 == 0)
                        one->stroke(3, g / 3, 80, 60, true);
                    if (g == 90)
                        one->stamp(rle(Glider), 50, 20);
                    if (g == 100)
                        one->undo();   // the glider, ten generations later
                }
                seen.push_back(bytes(w));
            }
            QCOMPARE(w.past(), 150);
            const uint64_t end = w.hash();
            for (int g = 149; g >= 0; --g) {
                QVERIFY(w.back());
                QCOMPARE(w.generation(), uint64_t(g));
                QVERIFY2(bytes(w) == seen[size_t(g)], qPrintable(QString("%1, back to %2").arg(text).arg(g)));
            }
            QVERIFY(!w.back());
            for (int g = 1; g <= 150; ++g) {
                w.step();
                QVERIFY2(bytes(w) == seen[size_t(g)], qPrintable(QString("%1, forward to %2").arg(text).arg(g)));
            }
            QCOMPARE(w.hash(), end);
            for (int g = 0; g < 60; ++g) {
                w.step();
                straight.step();
            }
            QVERIFY(bytes(w) == bytes(straight));
            QCOMPARE(w.generation(), straight.generation());
        }
    }

    // An edit at a generation gone back to: the world goes on from there, what came after is lost, its edits too.
    void anEditInThePastMakesANewWay()
    {
        World w(100, 70), straight(100, 70);
        for (World *one : {&w, &straight}) {
            one->soup(0.3, 9);
            one->setPast(1 << 20, 1000);
            for (int g = 0; g < 20; ++g)
                one->step();
            one->stamp(rle(Block), 10, 10);
        }
        const Cells before = live(w);
        for (int g = 0; g < 10; ++g)
            w.step();
        w.stamp(rle(Glider), 40, 40);
        for (int g = 0; g < 10; ++g)
            w.back();
        QCOMPARE(live(w), before);
        QVERIFY(!w.redo());
        for (World *one : {&w, &straight})
            one->stamp(rle(Lwss), 60, 20);
        for (int g = 0; g < 30; ++g) {
            w.step();
            straight.step();
        }
        QCOMPARE(live(w), live(straight));
        for (World *one : {&w, &straight}) {   // the ship, the block (not the glider), the soup
            QVERIFY(one->undo());
            QVERIFY(one->undo());
        }
        QCOMPARE(live(w), live(straight));
        QVERIFY(w.undo());
        QVERIFY(!w.undo());
    }

    // Only the edits still there at a generation gone back to are undone.
    void undoInThePast()
    {
        World w(40, 40);
        w.setPast(1 << 20, 100);
        w.stamp(rle(Block), 5, 5);
        w.step();
        w.stamp(rle(Block), 15, 15);
        w.step();
        w.stamp(rle(Block), 25, 25);
        QVERIFY(w.back());
        QCOMPARE(w.population(), 8);
        QVERIFY(w.undo());   // the second block: from here on, the third never was
        QCOMPARE(w.population(), 4);
        QVERIFY(w.redo());
        QCOMPARE(w.population(), 8);
        QVERIFY(w.back());   // the undo and the redo were edits of that generation
        QCOMPARE(w.population(), 4);
        w.step();
        QCOMPARE(w.population(), 8);
        QVERIFY(w.undo() && w.undo() && !w.undo());
        w.beginEdit();
        QVERIFY(!w.back());   // not in the middle of an edit
        w.endEdit();
    }

    void thePastHasLimits()
    {
        World w(64, 64);
        w.soup(0.4, 2);
        for (int g = 0; g < 10; ++g)
            w.step();
        QCOMPARE(w.past(), 0);   // none is kept unless asked
        w.setPast(1 << 20, 7);
        for (int g = 0; g < 20; ++g)
            w.step();
        QCOMPARE(w.past(), 7);
        w.setPast(1500, 100);
        for (int g = 0; g < 50; ++g)
            w.step();
        QVERIFY(w.past() >= 1 && w.past() < 50);
        w.back();
        w.setPast(0, 0);
        QCOMPARE(w.past(), 0);
        const uint64_t g = w.generation();
        w.step();
        QCOMPARE(w.generation(), g + 1);
        // another rule from a generation gone back to: another way
        w.setPast(1 << 20, 100);
        World other = w;
        w.step();
        w.back();
        w.setRule(rule("B36/S23"));
        other.setRule(rule("B36/S23"));
        for (int i = 0; i < 30; ++i) {
            w.step();
            other.step();
        }
        QCOMPARE(live(w), live(other));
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
        QVERIFY(!b.undo());
        // dying cells come along when the rule has their stage
        World c(10, 10), d(10, 10), e(10, 10);
        c.setRule(rule("B2/S/8"));
        c.stamp(rle("x = 3, y = 1, rule = /2/8\nBAG!"), 0, 0);
        d.setRule(rule("B2/S/4"));
        d.copyFrom(c, 1, 0);
        QCOMPARE(d.toPattern().cells[1], uint8_t(2));
        QCOMPARE(d.toPattern().cells[2], uint8_t(1));
        QCOMPARE(d.toPattern().cells[3], uint8_t(0));
        e.copyFrom(c, 1, 0);
        QCOMPARE(live(e), (Cells {{2, 0}}));
        QCOMPARE(int(e.display()[1]), 0);
    }
};

QTEST_GUILESS_MAIN(TestWorld)
#include "tst_world.moc"
