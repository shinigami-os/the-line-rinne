// The singleton without a QML engine: screens to worlds and placements, a world kept while its group keeps its size,
// play and edits reaching every world, the settings reaching new worlds.
#include "Rinne.h"

#include <QSignalSpy>
#include <QtTest>
#include <atomic>

using namespace rinne;

namespace {

QVariantMap screen(const char *name, int x, int y, int width, int height)
{
    return {{"name", name}, {"x", x}, {"y", y}, {"width", width}, {"height", height}};
}

const QVariantList Laptop = {
    screen("eDP-1", 0, 0, 2560, 1440),
    screen("DP-2", 2560, 0, 1920, 1080),
    screen("HDMI-A-1", 4480, 0, 1920, 1080),
};

} // namespace

class TestRinne : public QObject {
    Q_OBJECT

private slots:
    void placesTheLaptopsScreens()
    {
        Rinne r;
        QSignalSpy layout(&r, &Rinne::layoutChanged);
        r.setScreens(Laptop);
        QCOMPARE(layout.count(), 1);
        const Placement d = r.placement("DP-2");
        QCOMPARE(d.group, 0);
        QCOMPARE(d.view.cellX, 320);
        QCOMPARE(d.view.cols, 240);
        QCOMPARE(d.view.rows, 135);
        QCOMPARE(d.screen, QSize(1920, 1080));
        QCOMPARE(r.placement("nowhere").group, -1);
        QTRY_VERIFY(r.snapshot(0));
        QCOMPARE(r.snapshot(0)->width, 800);
        QCOMPARE(r.snapshot(0)->height, 180);
        QVERIFY(!r.snapshot(1));
    }

    void aScreenWithItsOwnWorld()
    {
        Rinne r;
        r.setScreens(Laptop);
        r.setOwnWorld({"HDMI-A-1"});
        QCOMPARE(r.placement("HDMI-A-1").group, 1);
        QCOMPARE(r.placement("HDMI-A-1").view.cellX, 0);
        QCOMPARE(r.snapshot(0)->width, 560);
        QCOMPARE(r.snapshot(1)->width, 240);
    }

    // The same sizes keep the world (a screen renamed, the same list again); a new cell size makes it again.
    void aWorldStaysWhileItsSizeStays()
    {
        Rinne r;
        r.setScreens(Laptop);
        const Runner *first = r.runner(0);
        QVariantList renamed = Laptop;
        renamed[2] = screen("HDMI-A-2", 4480, 0, 1920, 1080);
        r.setScreens(renamed);
        QCOMPARE(r.runner(0), first);
        QCOMPARE(r.placement("HDMI-A-2").view.cellX, 560);
        r.setCell(16);
        QVERIFY(r.runner(0) != first);
        QCOMPARE(r.snapshot(0)->width, 400);
        r.setCell(2);   // below the smallest size
        QCOMPARE(r.cell(), 4);
    }

    void playsAndEditsEveryWorld()
    {
        Rinne r;
        r.setScreens(Laptop);
        r.setOwnWorld({"eDP-1"});
        QSignalSpy published(&r, &Rinne::published);
        r.soup(0.3);
        QTRY_VERIFY(r.snapshot(0)->population > 0 && r.snapshot(1)->population > 0);
        QVERIFY(published.count() >= 2);
        r.setSpeed(60);
        r.setPlaying(true);
        QTRY_VERIFY(r.snapshot(0)->generation >= 5 && r.snapshot(1)->generation >= 5);
        r.setPlaying(false);
        r.clear();
        QTRY_VERIFY(r.snapshot(0)->population == 0 && r.snapshot(1)->population == 0);
        const uint64_t g = r.snapshot(0)->generation;
        r.step();
        QTRY_COMPARE(r.snapshot(0)->generation, g + 1);
    }

    // The worlds stop and leave their screens when the last object holding them goes, not before.
    void stopsWhenTheLastHolderGoes()
    {
        Rinne r;
        auto *a = new QObject, *b = new QObject;
        r.hold(a);
        r.hold(b);
        r.setScreens(Laptop);
        r.setPlaying(true);
        delete a;
        QVERIFY(r.playing());
        QCOMPARE(r.screens().size(), 3);
        delete b;
        QVERIFY(!r.playing());
        QVERIFY(r.screens().isEmpty());
        QCOMPARE(r.placement("DP-2").group, -1);
    }

    // A rule and a trail set before the screens reach the worlds made later; a bad rule is refused.
    void settingsReachNewWorlds()
    {
        std::atomic<bool> checked = false, ok = false;   // before `r`: its worker may still write them as it ends
        Rinne r;
        r.setRule("B36/S23");
        r.setRule("nonsense");
        QCOMPARE(r.rule(), QString("B36/S23"));
        r.setTrail(40);
        QCOMPARE(r.trail(), 15);
        r.setScreens({screen("probe", 0, 0, 640, 480)});
        Rule highLife;
        QVERIFY(Rule::parse("B36/S23", highLife));
        r.runner(0)->post([&, highLife](World &w) {
            ok = w.rule() == highLife && w.trail() == 15;
            checked = true;
        });
        QTRY_VERIFY(checked);
        QVERIFY(ok);
    }
};

QTEST_GUILESS_MAIN(TestRinne)
#include "tst_rinne.moc"
