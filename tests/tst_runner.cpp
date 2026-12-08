// The runner: a world on its worker thread, edits queued to it, play / pause / one step, snapshots that never change
// once held, the settle period in them, and saving and loading the world.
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
        a->save(path);
        QTRY_VERIFY(QFile::exists(path));

        auto *b = new Runner(80, 50, &m_thread);
        bool done = false, ok = false;
        connect(b, &Runner::loaded, this, [&](bool success) {
            done = true;
            ok = success;
        });
        b->load(path);
        QTRY_VERIFY(done);
        QVERIFY(ok);
        QCOMPARE(b->latest()->generation, uint64_t(7));
        QCOMPARE(b->latest()->population, a->latest()->population);
        // the same live cells (a loaded world has no trails or births yet: compare alive or not)
        const auto &da = a->latest()->display, &db = b->latest()->display;
        for (size_t i = 0; i < da.size(); ++i)
            QCOMPARE(da[i] >= World::Born, db[i] >= World::Born);

        done = false;
        b->load(dir.filePath("missing.rle"));
        QTRY_VERIFY(done);
        QVERIFY(!ok);
        a->deleteLater();
        b->deleteLater();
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
