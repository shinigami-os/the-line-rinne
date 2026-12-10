// The idle corruption's world: its live cells follow Life, a cell that dies stays black, the end leaves every cell
// black, and the whole of it rolls back to a clear grid.
#include "Burn.h"
#include "World.h"

#include <QtTest>

using namespace rinne;

class TestBurn : public QObject {
    Q_OBJECT

private slots:
    // Away from the edges, the live cells are those of a plain Life world, generation after generation.
    void liveCellsFollowLife()
    {
        const Pattern r = methuselahs().front();
        Burn b(240, 240);
        World w(240, 240);
        b.land(r, 118, 118);
        w.stamp(r, 118, 118);
        for (int g = 0; g < 120; ++g) {
            b.step();
            b.tick();
            w.step();
            for (int y = 0; y < 240; ++y)
                for (int x = 0; x < 240; ++x)
                    QCOMPARE(b.at(x, y) == Burn::Alive, w.alive(x, y));
        }
    }

    // A cell that has been alive is never clear again: it lives, or it is black.
    void deadStaysBlack()
    {
        Burn b(120, 80, 7);
        std::vector<bool> lived(size_t(120) * 80, false);
        for (int i = 0; i < 6; ++i)
            QVERIFY(b.landSomewhere(methuselahs()));
        int clear = b.clearCount();
        for (int g = 0; g < 200; ++g) {
            for (int y = 0; y < 80; ++y)
                for (int x = 0; x < 120; ++x) {
                    const size_t i = size_t(y) * 120 + x;
                    if (b.at(x, y) == Burn::Alive)
                        lived[i] = true;
                    else if (lived[i])
                        QCOMPARE(b.at(x, y), Burn::Black);
                }
            b.step();
            b.tick();
            QVERIFY(b.clearCount() <= clear);
            clear = b.clearCount();
        }
        QVERIFY(b.clearCount() < 120 * 80);
    }

    // The stains close in a ring at a time; the end leaves every cell black, the live ones too.
    void theEndIsBlack()
    {
        Burn b(60, 40);
        b.land(methuselahs().front(), 28, 18);
        b.tick();
        const int before = b.clearCount();
        b.erode();
        QVERIFY(b.clearCount() < before);
        QVERIFY(b.clearCount() > 0);
        b.erode(true);
        b.tick();
        QCOMPARE(b.clearCount(), 0);
        for (int y = 0; y < 40; ++y)
            for (int x = 0; x < 60; ++x)
                QCOMPARE(b.at(x, y), Burn::Black);
    }

    // Every tick undone, the last first: the grid is clear again, exactly as it started.
    void rollsBackToClear()
    {
        Burn b(100, 70, 3);
        for (int g = 0; g < 150; ++g) {
            if (g % 20 == 0)
                b.landSomewhere(methuselahs());
            b.step();
            if (g > 120)
                b.erode();
            b.tick();
        }
        b.erode(true);   // not a tick yet: rolled back with the last one
        QCOMPARE(b.clearCount(), 0);
        QVERIFY(b.ticks() > 0);
        int backs = 0;
        while (b.back())
            ++backs;
        QCOMPARE(backs, 150);
        QCOMPARE(b.clearCount(), 100 * 70);
        for (uint8_t c : b.cells())
            QCOMPARE(c, uint8_t(Burn::Clear));
    }

    void noRoomNoLanding()
    {
        Burn b(8, 8);
        QVERIFY(!b.landSomewhere(methuselahs()));
        QCOMPARE(b.clearCount(), 64);
    }
};

QTEST_GUILESS_MAIN(TestBurn)
#include "tst_burn.moc"
