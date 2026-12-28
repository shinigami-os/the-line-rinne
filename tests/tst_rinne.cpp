// The singleton without a QML engine: screens to worlds and placements, a world kept while its group keeps its size,
// play and edits reaching every world, a world running only while a view draws it, the cells kept across a layout
// change, saving and restoring in place, the very first world, Add life, the drops of the music, going back in time, the
// settings reaching new worlds.
#include "Rinne.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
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

const char *Block = "x = 2, y = 2\n2o$2o!";

bool aliveAt(const Snapshot &s, int x, int y)
{
    return s.display[size_t(y) * s.width + x] >= World::Born;
}

// every live cell inside `area`, and at least one
bool allIn(const Snapshot &s, const QRect &area)
{
    int n = 0;
    for (int y = 0; y < s.height; ++y)
        for (int x = 0; x < s.width; ++x)
            if (aliveAt(s, x, y)) {
                if (!area.contains(x, y))
                    return false;
                ++n;
            }
    return n > 0;
}

QRect areaOf(const Rinne &r, const char *screen)
{
    const ViewPlan v = r.placement(screen).view;
    return QRect(v.cellX, v.cellY, v.cols, v.rows);
}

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
        QCOMPARE(r.worldSize("eDP-1"), QSize(560, 180));
        QCOMPARE(r.worldSize("HDMI-A-1"), QSize(240, 135));
        QCOMPARE(r.worldSize("nowhere"), QSize());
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
        QObject e, d;   // stand-ins for views drawing each world
        r.setProperty("start", "empty");
        r.setScreens(Laptop);
        r.setOwnWorld({"eDP-1"});
        r.setViewDrawing(&e, "eDP-1", true);
        r.setViewDrawing(&d, "DP-2", true);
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

    // The dashboard's figures: per world, its screens, generation, population, generations and frames a second since the
    // last call.
    void figuresForTheDashboard()
    {
        Rinne r;
        QObject d;
        r.setProperty("start", "empty");
        r.setScreens(Laptop);
        r.setOwnWorld({"HDMI-A-1"});
        r.setViewDrawing(&d, "DP-2", true);
        QTRY_VERIFY(r.snapshot(0) && r.snapshot(1));
        QVariantList f = r.figures();
        QCOMPARE(f.size(), 2);
        QCOMPARE(f.at(0).toMap().value("screens").toStringList(), QStringList({"eDP-1", "DP-2"}));
        QCOMPARE(f.at(0).toMap().value("generationsPerSecond").toDouble(), 0.0);   // nothing measured yet
        r.soup(0.3);
        r.setSpeed(60);
        r.setPlaying(true);
        for (int i = 0; i < 6; ++i)
            r.frameDrawn("DP-2");
        QTRY_VERIFY(r.snapshot(0)->generation >= 10);
        QTest::qWait(100);
        f = r.figures();
        const QVariantMap linked = f.at(0).toMap();
        QVERIFY(linked.value("generation").toULongLong() >= 10);
        QVERIFY(linked.value("population").toInt() > 0);
        QVERIFY(linked.value("generationsPerSecond").toDouble() > 0);
        QVERIFY(linked.value("running").toBool());
        QVERIFY(linked.value("framesPerSecond").toMap().value("DP-2").toDouble() > 0);
        QCOMPARE(f.at(1).toMap().value("running").toBool(), false);   // HDMI-A-1: no view draws it
        r.setPlaying(false);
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

    // A world steps only while it plays and some view draws one of its screens.
    void runsOnlyWhileAViewDraws()
    {
        Rinne r;
        QObject view;
        r.setProperty("start", "empty");
        r.setScreens(Laptop);
        r.setOwnWorld({"HDMI-A-1"});
        r.setPlaying(true);
        QVERIFY(!r.running(0) && !r.running(1));
        r.setViewDrawing(&view, "HDMI-A-1", true);
        QVERIFY(!r.running(0) && r.running(1));
        r.setPlaying(false);
        QVERIFY(!r.running(1));
        r.setPlaying(true);
        r.setViewDrawing(&view, "HDMI-A-1", false);
        QVERIFY(!r.running(1));
    }

    // eDP-1 goes: the world of DP-2 and HDMI-A-1 is made again, and a block on DP-2 is still where it was on DP-2.
    void aLayoutChangeKeepsTheCellsOnTheScreens()
    {
        Rinne r;
        r.setProperty("start", "empty");
        r.setScreens(Laptop);
        QTest::qWait(20);   // the first worlds filled (empty)
        QVERIFY(r.stamp(Block, "DP-2", 10, 10));
        QTRY_VERIFY(aliveAt(*r.snapshot(0), 330, 10));
        r.setScreens({Laptop[1], Laptop[2]});
        QCOMPARE(r.placement("DP-2").view.cellX, 0);
        QTRY_VERIFY(r.snapshot(0)->population == 4 && aliveAt(*r.snapshot(0), 10, 10) && aliveAt(*r.snapshot(0), 11, 11));
    }

    // Saved with the three screens, read back with HDMI-A-1 alone: the block lands where it was on HDMI-A-1.
    void savesAndRestoresInPlace()
    {
        QTemporaryDir dir;
        {
            Rinne a;
            a.setProperty("stateDir", dir.path());
            a.setProperty("start", "empty");
            a.setScreens(Laptop);
            QTest::qWait(20);
            QVERIFY(a.stamp(Block, "HDMI-A-1", 5, 6));
            QTRY_VERIFY(aliveAt(*a.snapshot(0), 565, 6));
        }   // saved as it ends
        QVERIFY(QFile::exists(dir.filePath("linked.rle")));
        Rinne b;
        b.setProperty("stateDir", dir.path());
        b.setScreens({Laptop[2]});
        QTRY_VERIFY(b.snapshot(0)->population == 4 && aliveAt(*b.snapshot(0), 5, 6));
    }

    // Nothing saved yet: "Kira Linux" burning in the middle of the primary screen.
    void theFirstWorldIsKiraLinux()
    {
        QTemporaryDir dir;
        Rinne r;
        r.setProperty("stateDir", dir.path());
        r.setProperty("primaryScreen", "DP-2");
        r.setScreens(Laptop);
        QTRY_VERIFY(r.snapshot(0)->population > 100);
        QVERIFY(allIn(*r.snapshot(0), areaOf(r, "DP-2")));
    }

    // A methuselah lands on a screen that draws.
    void addLifeLandsWhereAScreenDraws()
    {
        Rinne r;
        QObject view;
        r.setProperty("start", "empty");
        r.setScreens(Laptop);
        r.setViewDrawing(&view, "HDMI-A-1", true);
        QTest::qWait(20);
        r.addLife(0);
        QTRY_VERIFY(r.snapshot(0)->population > 0);
        QVERIFY(allIn(*r.snapshot(0), areaOf(r, "HDMI-A-1")));
    }

    // An empty world repeats at once (period 1): after the delay it gets life; with "keep" it stays empty.
    // A bass hit drops something on a screen that draws, while its world runs; it is no edit to undo.
    void aBassHitDropsLife()
    {
        Rinne r;
        r.setProperty("start", "empty");
        r.setScreens(Laptop);
        QTest::qWait(20);
        const QList<qreal> low(64, 0.1), high(64, 0.6);
        QObject view;
        r.setViewDrawing(&view, "DP-2", true);
        r.hear(low);
        r.hear(high);
        QTest::qWait(300);
        QCOMPARE(r.snapshot(0)->population, 0);   // it does not run
        r.setSpeed(1);
        r.setPlaying(true);
        // (again until it shows: one flower in a few hundred is empty)
        QTRY_VERIFY((r.hear(low), r.hear(high), r.snapshot(0)->population > 0));
        QVERIFY(allIn(*r.snapshot(0), areaOf(r, "DP-2")));
        const int dropped = r.snapshot(0)->population;
        r.setPlaying(false);
        r.undo("DP-2");
        QVERIFY(r.drop("x = 2, y = 2\n2o$2o!", "eDP-1", 5, 5));
        QTRY_VERIFY(r.aliveAt("eDP-1", 5, 5));
        r.undo("eDP-1");
        QTest::qWait(50);
        QVERIFY(r.aliveAt("eDP-1", 5, 5));
        QCOMPARE(r.snapshot(0)->population, dropped + 4);
        r.hear({});   // the visualiser went off
    }

    void aSettledWorldGetsLife()
    {
        Rinne r;
        QObject view;
        r.setProperty("start", "empty");
        r.setProperty("settledDelay", 1);
        r.setSpeed(60);
        r.setScreens({Laptop[2]});
        r.setViewDrawing(&view, "HDMI-A-1", true);
        r.setPlaying(true);
        QTRY_VERIFY_WITH_TIMEOUT(r.snapshot(0)->population > 0, 8000);

        Rinne k;
        k.setProperty("start", "empty");
        k.setProperty("settled", "keep");
        k.setProperty("settledDelay", 1);
        k.setSpeed(60);
        k.setScreens({Laptop[2]});
        k.setViewDrawing(&view, "HDMI-A-1", true);
        k.setPlaying(true);
        QTest::qWait(2500);
        QVERIFY(k.snapshot(0)->generation > 90);
        QCOMPARE(k.snapshot(0)->population, 0);
    }

    // Editing in a screen's own cells: a stroke, a turned stamp, undo and redo of a whole edit, copying a rectangle.
    void editsInAScreensCells()
    {
        Rinne r;
        r.setProperty("start", "empty");
        r.setScreens(Laptop);
        QTest::qWait(20);
        QCOMPARE(r.groupOf("DP-2"), 0);
        QCOMPARE(r.groupOf("nowhere"), -1);
        QCOMPARE(r.screensOf(0), QStringList({"eDP-1", "DP-2", "HDMI-A-1"}));
        QCOMPARE(r.cellAt("DP-2", 17, 9), QPoint(2, 1));
        QCOMPARE(r.pointOf("DP-2", 2, 1), QPointF(16, 8));
        r.beginEdit("DP-2");
        r.stroke("DP-2", 0, 0, 9, 0, true);
        r.stroke("DP-2", 9, 0, 9, 4, true);
        r.endEdit("DP-2");
        QTRY_COMPARE(r.snapshot(0)->population, 14);
        QVERIFY(r.aliveAt("DP-2", 9, 4) && aliveAt(*r.snapshot(0), 320 + 9, 4));
        r.undo("DP-2");   // the whole edit at once
        QTRY_COMPARE(r.snapshot(0)->population, 0);
        r.redo("DP-2");
        QTRY_COMPARE(r.snapshot(0)->population, 14);
        r.clearWorld("DP-2");
        QTRY_COMPARE(r.snapshot(0)->population, 0);
        // a glider turned a quarter clockwise, its whole rectangle written
        QVERIFY(r.stamp("x = 3, y = 3\nbo$2bo$3o!", "HDMI-A-1", 5, 5, 1, true));
        QTRY_COMPARE(r.snapshot(0)->population, 5);
        const QString rle = r.copy("HDMI-A-1", 0, 0, 20, 20);
        Pattern p;
        QVERIFY(readPattern(rle.toStdString(), p));
        Pattern glider;
        QVERIFY(readRle("x = 3, y = 3\nbo$2bo$3o!", glider));
        QVERIFY(p.sameCells(glider.transformed(1)));
        QVERIFY(r.copy("HDMI-A-1", 100, 100, 5, 5).isEmpty());
        r.clearWorld("eDP-1");
        r.soupAt("eDP-1", 4, 6, 32, 32);
        QTRY_VERIFY(r.snapshot(0)->population > 100);
        QVERIFY(allIn(*r.snapshot(0), QRect(4, 6, 32, 32)));   // eDP-1's cells are the world's first ones
    }

    // One world stepped alone, then back over its generations with the edits made there, and on again over the same ones.
    // While the editor is open it keeps more of them.
    void goesBackInOneWorld()
    {
        Rinne r;
        r.setProperty("start", "empty");
        r.setScreens(Laptop);
        r.setOwnWorld({"eDP-1"});
        QTest::qWait(20);
        const int world = r.groupOf("DP-2");
        QCOMPARE(r.past("DP-2"), 0);
        QCOMPARE(r.past("nowhere"), 0);
        QVERIFY(r.stamp("x = 3, y = 1\n3o!", "DP-2", 5, 5));
        r.stepWorld("DP-2");
        QVERIFY(r.stamp(Block, "DP-2", 20, 20));
        r.stepWorld("DP-2");
        QTRY_COMPARE(r.past("DP-2"), 2);
        QCOMPARE(r.snapshot(world)->population, 7);
        QCOMPARE(r.past("eDP-1"), 0);
        r.back("DP-2");
        QTRY_COMPARE(r.past("DP-2"), 1);
        QVERIFY(r.aliveAt("DP-2", 6, 4) && r.aliveAt("DP-2", 20, 20));
        r.back("DP-2", 5);   // no further than what is kept
        QTRY_COMPARE(r.past("DP-2"), 0);
        QCOMPARE(r.snapshot(world)->population, 3);
        QCOMPARE(r.snapshot(world)->generation, uint64_t(0));
        QVERIFY(r.aliveAt("DP-2", 5, 5));
        r.stepWorld("DP-2");
        r.stepWorld("DP-2");
        QTRY_COMPARE(r.past("DP-2"), 2);
        QCOMPARE(r.snapshot(world)->population, 7);

        for (int i = 0; i < 400; ++i)
            r.stepWorld("DP-2");
        QTRY_COMPARE(r.snapshot(world)->generation, uint64_t(402));
        QCOMPARE(r.past("DP-2"), 300);
        r.setEditing(true);
        for (int i = 0; i < 100; ++i)
            r.stepWorld("DP-2");
        QTRY_COMPARE(r.past("DP-2"), 400);
    }

    // A world of two screens as one of them sees it: the world, then the screens, in that screen's cells.
    void viewsInAScreensCells()
    {
        Rinne r;
        r.setScreens({Laptop[1], Laptop[2]});
        auto view = [&r](const char *screen, int i) {
            const QVariantMap v = r.viewsOf(screen).at(i).toMap();
            return std::pair(v.value("screen").toString(),
                QRect(v.value("x").toInt(), v.value("y").toInt(), v.value("width").toInt(), v.value("height").toInt()));
        };
        QCOMPARE(r.viewsOf("DP-2").size(), 3);
        QCOMPARE(view("HDMI-A-1", 0), std::pair(QString(), QRect(-240, 0, 480, 135)));
        QCOMPARE(view("HDMI-A-1", 1), std::pair(QString("DP-2"), QRect(-240, 0, 240, 135)));
        QCOMPARE(view("HDMI-A-1", 2), std::pair(QString("HDMI-A-1"), QRect(0, 0, 240, 135)));
        QCOMPARE(view("DP-2", 2), std::pair(QString("HDMI-A-1"), QRect(240, 0, 240, 135)));
        QVERIFY(r.viewsOf("nowhere").isEmpty());
    }

    // Under Brian's Brain: a copy keeps the dying cells and says its rule, and so does a layout change.
    void dyingCellsAreCarried()
    {
        Rinne r;
        r.setProperty("start", "empty");
        r.setRule("/2/3");
        QCOMPARE(r.rule(), QString("B2/S/3"));
        QCOMPARE(r.fade(), 1);
        r.setScreens({screen("probe", 0, 0, 640, 480)});
        QTest::qWait(20);   // filled (empty)
        const QString ship = "x = 2, y = 2, rule = B2/S/3\n2B$2A!";
        QVERIFY(r.stamp(ship, "probe", 5, 5));
        QTRY_COMPARE(r.snapshot(0)->population, 2);
        QVERIFY(!r.aliveAt("probe", 5, 5) && r.aliveAt("probe", 5, 6));
        Pattern put, got;
        QVERIFY(readPattern(ship.toStdString(), put));
        QVERIFY(readPattern(r.copy("probe", 0, 0, 20, 20).toStdString(), got));
        QVERIFY(got.sameCells(put));
        QCOMPARE(got.rule, std::string("B2/S/3"));
        r.setScreens({screen("probe", 0, 0, 800, 480)});   // wider: a new world, the cells carried over
        QTRY_COMPARE(r.snapshot(0)->population, 2);
        QCOMPARE(r.snapshot(0)->width, 100);
        QVERIFY(readPattern(r.copy("probe", 5, 5, 2, 2).toStdString(), got));
        QVERIFY(got.sameCells(put));
        r.setRule("B3/S23");
        r.setTrail(6);
        QCOMPARE(r.fade(), 6);
        r.setRule("B3/S23/40");
        QCOMPARE(r.fade(), 38);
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
