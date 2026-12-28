// The runner: a world on its worker thread, edits queued to it, play / pause / one step, snapshots that never change
// once held, the settle period in them, what a view uploads, and saving and loading the world.
#include "Runner.h"

#include <QTemporaryDir>
#include <QThread>
#include <QtTest>

using namespace rinne;

namespace {

Pattern blinker()
{
    return Pattern::line(3);
}

} // namespace

class TestRunner : public QObject {
    Q_OBJECT

private:
    QThread m_thread;

private slots:
    void initTestCase() { m_thread.start(); }

    void cleanupTestCase()
    {
        m_thread.quit();
        m_thread.wait();
    }

    void editsPlayPauseAndStep()
    {
        auto *r = new Runner(64, 64, &m_thread);
        QCOMPARE(r->latest()->width, 64);
        r->post([](World &w) { w.stamp(blinker(), 10, 10); });
        QTRY_COMPARE(r->latest()->population, 3);

        r->setSpeed(60);
        r->setPlaying(true);
        QTRY_VERIFY(r->latest()->generation >= 6);
        QTRY_COMPARE(r->latest()->period, 2);   // a blinker alone: the whole world repeats every 2
        r->setPlaying(false);
        QTest::qWait(100);   // a tick already queued may still land
        const uint64_t paused = r->latest()->generation;
        QTest::qWait(200);
        QCOMPARE(r->latest()->generation, paused);
        r->stepOnce();
        QTRY_COMPARE(r->latest()->generation, paused + 1);

        r->post([](World &w) { w.set(40, 40, true); });   // an edit: nothing is known to repeat any more
        QTRY_COMPARE(r->latest()->population, 4);
        QCOMPARE(r->latest()->period, 0);
        r->deleteLater();
    }

    void aHeldSnapshotNeverChanges()
    {
        auto *r = new Runner(48, 48, &m_thread);
        r->post([](World &w) { w.soup(0.4, 9); });
        QTRY_VERIFY(r->latest()->population > 0);
        const std::shared_ptr<const Snapshot> held = r->latest();
        const std::vector<uint8_t> cells = held->display;
        const uint64_t generation = held->generation;
        r->setSpeed(60);
        r->setPlaying(true);
        QTRY_VERIFY(r->latest()->generation >= generation + 20);
        r->setPlaying(false);
        QCOMPARE(held->generation, generation);
        QVERIFY(held->display == cells);
        r->deleteLater();
    }

    void savesAndLoads()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("rinne/world.rle");   // the folder is made on save
        auto *a = new Runner(80, 50, &m_thread);
        a->post([](World &w) {
            w.soup(0.3, 21);
            for (int i = 0; i < 7; ++i)
                w.step();
        });
        QTRY_COMPARE(a->latest()->generation, uint64_t(7));
        a->save(path, {});
        QTRY_VERIFY(QFile::exists(path));

        auto *b = new Runner(80, 50, &m_thread);
        bool done = false, ok = false;
        connect(b, &Runner::loaded, this, [&](bool success) {
            done = true;
            ok = success;
        });
        b->load(path, {});
        QTRY_VERIFY(done);
        QVERIFY(ok);
        QCOMPARE(b->latest()->generation, uint64_t(7));
        QCOMPARE(b->latest()->population, a->latest()->population);
        // the same live cells (a loaded world has no trails or births yet: compare alive or not)
        const auto &da = a->latest()->display, &db = b->latest()->display;
        for (size_t i = 0; i < da.size(); ++i)
            QCOMPARE(da[i] >= World::Born, db[i] >= World::Born);

        done = false;
        b->load(dir.filePath("missing.rle"), {});
        QTRY_VERIFY(done);
        QVERIFY(!ok);
        a->deleteLater();
        b->deleteLater();
    }

    // What a view uploads: the tiles that changed since its last upload, cut to what it shows.
    void changedCellsOfAView()
    {
        auto *r = new Runner(100, 70, &m_thread);   // tiles of 32: 4 x 3, the last ones cut
        const uint64_t start = r->latest()->version;
        const QRect view(20, 10, 60, 40);
        QCOMPARE(changedCells(*r->latest(), view, 0), view);   // never uploaded: all of it
        QCOMPARE(changedCells(*r->latest(), view, start), QRect());
        r->post([](World &w) { w.set(70, 45, true); });   // tile (2, 1): cells 64..95 x 32..63
        QTRY_VERIFY(r->latest()->version > start);
        QCOMPARE(changedCells(*r->latest(), view, start), QRect(64, 32, 16, 18));
        QCOMPARE(changedCells(*r->latest(), QRect(0, 0, 30, 30), start), QRect());   // another view: nothing new
        const uint64_t edited = r->latest()->version;
        r->post([](World &w) { w.set(5, 65, true); });   // tile (0, 2), outside the view
        QTRY_VERIFY(r->latest()->version > edited);
        QCOMPARE(changedCells(*r->latest(), view, edited), QRect());
        QCOMPARE(changedCells(*r->latest(), QRect(0, 60, 100, 10), edited), QRect(0, 64, 32, 6));
        r->deleteLater();
    }

    // Saved with its place: read back at another place with the same cell size, the cells keep their place on the
    // screens; with another cell size they land at the top-left.
    void aSavedWorldLandsInPlace()
    {
        World w(60, 40);
        Pattern block;
        QVERIFY(readRle("x = 2, y = 2\n2o$2o!", block));
        w.stamp(block, 30, 20);
        const std::string text = worldToRle(w, {800, 0, 8});
        World there(60, 40);
        QVERIFY(worldFromRle(there, text, {720, 16, 8}));   // 10 cells to the left, 2 up
        QVERIFY(there.alive(40, 18) && there.alive(41, 19) && there.population() == 4);
        World other(60, 40);
        QVERIFY(worldFromRle(other, text, {720, 16, 12}));
        QVERIFY(other.alive(30, 20) && other.population() == 4);
    }

    // Add life: a methuselah, inside the given areas only, and none when no area can hold it.
    void addLifeStaysInItsAreas()
    {
        World w(200, 100);
        const QRect area(120, 40, 50, 40);
        QVERIFY(addLife(w, methuselahs(), {area}, 3));
        const Pattern p = w.toPattern();
        int n = 0;
        for (int y = 0; y < p.height; ++y)
            for (int x = 0; x < p.width; ++x)
                if (p.at(x, y)) {
                    QVERIFY(area.contains(x, y));
                    ++n;
                }
        QVERIFY(n >= 5);
        World small(200, 100);
        QVERIFY(!addLife(small, methuselahs(), {QRect(0, 0, 2, 2)}, 3));
        QCOMPARE(small.population(), 0);
    }

    void worldTextKeepsDyingCells()
    {
        Rule brain;
        QVERIFY(Rule::parse("B2/S/3", brain));
        World a(40, 30);
        a.setRule(brain);
        a.soup(0.3, 3);
        for (int i = 0; i < 5; ++i)
            a.step();
        World b(40, 30);
        b.setRule(brain);
        QVERIFY(worldFromRle(b, worldToRle(a)));
        QCOMPARE(b.toPattern().cells, a.toPattern().cells);
        QCOMPARE(b.hash(), a.hash());
        a.step();
        b.step();
        QCOMPARE(b.toPattern().cells, a.toPattern().cells);
        // read back under Life: the live cells
        World c(40, 30);
        QVERIFY(worldFromRle(c, worldToRle(a)));
        QCOMPARE(c.population(), a.population());
    }

    // A methuselah means nothing under a rule with dying states: a little soup lands there instead.
    void lifeForTheRule()
    {
        Rule brain;
        QVERIFY(Rule::parse("B2/S/3", brain));
        QCOMPARE(lifeFor(Rule::conway(), 1).size(), methuselahs().size());
        const std::vector<Pattern> patch = lifeFor(brain, 1);
        QCOMPARE(patch.size(), size_t(1));
        QCOMPARE(patch[0].width, 12);
        QVERIFY(patch[0].population() > 20 && patch[0].population() < 80);
        QVERIFY(!lifeFor(brain, 2)[0].sameCells(patch[0]));
    }

    void worldTextKeepsCellsAndGeneration()
    {
        World w(30, 20);
        w.soup(0.5, 4);
        w.step();
        w.step();
        World back(30, 20);
        QVERIFY(worldFromRle(back, worldToRle(w)));
        QCOMPARE(back.toPattern().cells, w.toPattern().cells);
        QCOMPARE(back.generation(), uint64_t(2));
        QVERIFY(!worldFromRle(back, "not a pattern"));
    }
};

QTEST_GUILESS_MAIN(TestRunner)
#include "tst_runner.moc"
