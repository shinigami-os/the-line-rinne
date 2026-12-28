// The editor's QML, driven as a user would (the pointer, the wheel, the keys) in a window that never shows: the overlay
// of one screen over the real module, with stand-ins for what only the quickshell program has (tests/stubs). The kit
// (TheLine.Ui) is the installed one. RINNE_SHOTS=<folder> also saves what it looks like (it needs a real platform, e.g.
// QT_QPA_PLATFORM=wayland: the offscreen one draws no shader).
#include <QGuiApplication>
#include <QImage>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickView>
#include <QTemporaryDir>
#include <QtTest>

class TestEditor : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_home;
    std::unique_ptr<QQuickView> m_view;

    // JavaScript in the test's document: the singletons by name, as the QML sees them.
    QVariant js(const QString &code)
    {
        QQmlExpression e(qmlContext(m_view->rootObject()), m_view->rootObject(), code);
        const QVariant v = e.evaluate();
        if (e.hasError())
            qWarning("%s", qPrintable(e.error().toString()));
        return v;
    }
    void type(const char *text)
    {
        for (const char *c = text; *c; ++c)
            QTest::keyClick(m_view.get(), *c);
    }
    void press(Qt::Key key, Qt::KeyboardModifiers modifiers = Qt::NoModifier) { QTest::keyClick(m_view.get(), key, modifiers); }
    // The key held down, as the shell's own repeat sends it, `times` more.
    void hold(Qt::Key key, int times)
    {
        for (int i = 0; i < times; ++i) {
            QKeyEvent e(QEvent::KeyPress, key, Qt::NoModifier, QString(), true);
            QCoreApplication::sendEvent(m_view.get(), &e);
        }
    }
    void move(int x, int y) { QTest::mouseMove(m_view.get(), QPoint(x, y)); }
    void scroll(QPoint pixels, QPoint angle, Qt::ScrollPhase phase, int x, int y, Qt::KeyboardModifiers modifiers)
    {
        QWheelEvent e(QPointF(x, y), m_view->mapToGlobal(QPointF(x, y)), pixels, angle, Qt::NoButton, modifiers, phase, false);
        QCoreApplication::sendEvent(m_view.get(), &e);
    }
    // The wheel turned by eighths of a degree (120: a notch away from the user). As Qt gives it on Wayland: with a pixel
    // delta too, and no phase.
    void wheel(int angle, int x, int y, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        scroll(QPoint(0, angle / 8), QPoint(0, angle), Qt::NoScrollPhase, x, y, modifiers);
    }
    // Two fingers moved by `pixels` on a touchpad.
    void fingers(QPoint pixels, int x, int y)
    {
        scroll({}, {}, Qt::ScrollBegin, x, y, Qt::NoModifier);
        scroll(pixels, pixels * 12, Qt::ScrollUpdate, x, y, Qt::NoModifier);
        scroll({}, {}, Qt::ScrollEnd, x, y, Qt::NoModifier);
    }
    // A second screen "B" on the right of "A": their world is twice as wide as what A shows.
    void linkB()
    {
        js("Rinne.screens = [Quickshell.screens[0], { name: 'B', x: 1920, y: 0, width: 1920, height: 1080 }];"
           "RinneEditor.close(); RinneEditor.openOn('A')");
        QCOMPARE(js("Rinne.worldSize('A')").toSize(), QSize(480, 135));
    }
    QPoint cellAt(int x, int y) { return js(QStringLiteral("RinneEditor.cellAt('A', %1, %2)").arg(x).arg(y)).toPoint(); }
    bool alive(const char *screen, int x, int y)
    {
        return js(QStringLiteral("Rinne.aliveAt('%1', %2, %3)").arg(QLatin1String(screen)).arg(x).arg(y)).toBool();
    }
    // What A shows: cells of that size, its cell (0, 0) there; the usual view when the size is 0.
    bool camera(int px, int x, int y)
    {
        const QVariantMap c = js("RinneEditor.cameras.A ?? {}").toMap();
        return c.value("px").toInt() == px && c.value("x").toInt() == x && c.value("y").toInt() == y;
    }
    void click(Qt::MouseButton button, int x, int y) { QTest::mouseClick(m_view.get(), button, Qt::NoModifier, QPoint(x, y)); }
    // The names on the compass's ruler.
    QStringList ruler() { return js("compass.patterns.map(p => p.name)").toStringList(); }
    void shot(const QString &name)
    {
        const QString dir = qEnvironmentVariable("RINNE_SHOTS");
        if (dir.isEmpty())
            return;
        QTest::qWait(700);   // everything has come in
        m_view->grabWindow().save(dir + QLatin1Char('/') + name + QStringLiteral(".png"));
    }

private slots:
    void initTestCase()
    {
        qputenv("XDG_DATA_HOME", m_home.path().toUtf8());
        m_view = std::make_unique<QQuickView>();
        m_view->engine()->addImportPath(QStringLiteral(RINNE_STUBS));
        m_view->engine()->addImportPath(QCoreApplication::applicationDirPath());
        m_view->setSource(QUrl::fromLocalFile(QStringLiteral(RINNE_EDITOR)));
        if (m_view->status() != QQuickView::Ready)
            QSKIP("the editor does not load here (The Line's kit, TheLine.Ui, is needed)");
        m_view->create();
        js(QStringLiteral("Catalogue.dirs = ['" RINNE_PATTERNS "']"));
    }

    void init()
    {
        js("Rinne.screens = Quickshell.screens; RinneEditor.close(); RinneEditor.openOn('A'); RinneEditor.cleared()");
        QVERIFY(js("RinneEditor.open").toBool());
        move(960, 540);
    }

    // "/" opens the compass, what is typed finds the pattern, Enter arms it.
    void searchFromTheKeyboard()
    {
        type("/");
        QVERIFY(js("RinneEditor.compass !== null").toBool());
        QCOMPARE(js("compass.place").toInt(), -1);
        type("copper");
        QCOMPARE(ruler(), QStringList({"Copperhead"}));
        QCOMPARE(js("compass.place").toInt(), 4);   // no family out: on the south ruler
        shot("search");
        press(Qt::Key_Return);
        QVERIFY(js("RinneEditor.compass === null").toBool());
        QCOMPARE(js("RinneEditor.armed.name").toString(), QString("Copperhead"));
    }

    // A letter does what it does in the search, not in the editor; Esc clears the search, then closes the compass, and
    // the editor stays.
    void searchTakesTheKeys()
    {
        type("/");
        type(" xr1");   // a soup, a turn, a favourite: not here (nor a leading space, which would play)
        QCOMPARE(js("RinneEditor.compassQuery").toString(), QString("xr1"));
        QVERIFY(js("RinneEditor.armed === null").toBool());
        QVERIFY(ruler().isEmpty());
        shot("search-none");
        press(Qt::Key_Return);   // nothing marked: nothing picked
        QVERIFY(js("RinneEditor.compass !== null").toBool());
        press(Qt::Key_Backspace);
        QCOMPARE(js("RinneEditor.compassQuery").toString(), QString("xr"));
        press(Qt::Key_Escape);
        QCOMPARE(js("RinneEditor.compassQuery").toString(), QString());
        QVERIFY(js("RinneEditor.compass !== null").toBool());
        press(Qt::Key_Escape);
        QVERIFY(js("RinneEditor.compass === null && RinneEditor.open").toBool());
    }

    // With a family's ruler out, typing narrows it; what is nowhere in it is looked for in every family.
    void searchNarrowsTheRulerOut()
    {
        QTest::mousePress(m_view.get(), Qt::RightButton, Qt::NoModifier, QPoint(960, 540));
        move(800, 380);   // out of the square by its top left corner: Oscillators
        QTRY_COMPARE(js("compass.rulerFamily").toInt(), 7);
        const int all = int(ruler().size());
        QVERIFY(all > 150);
        shot("oscillators");
        type("pul");
        const QStringList some = ruler();
        QVERIFY(!some.isEmpty() && some.size() < all && some.contains("Pulsar"));
        QVERIFY(!js("compass.everywhere").toBool());
        QCOMPARE(js("compass.chosen().name").toString(), some.first());
        shot("narrowed");
        for (int i = 0; i < 3; ++i)
            press(Qt::Key_Backspace);
        QCOMPARE(int(ruler().size()), all);
        type("glider gun");
        QVERIFY(js("compass.everywhere").toBool());
        QVERIFY(ruler().contains("Gosper glider gun"));
        QCOMPARE(js("compass.place").toInt(), 7);   // where the ruler was
        shot("everywhere");
        // let go over nothing: the search goes on
        QTest::mouseRelease(m_view.get(), Qt::RightButton, Qt::NoModifier, QPoint(800, 380), 200);
        QVERIFY(js("RinneEditor.compass !== null").toBool());
    }

    // The pattern under the pointer is the one marked, and the one a click picks, whatever the keys marked.
    void thePointerTakesTheMarkBack()
    {
        click(Qt::RightButton, 960, 540);
        QVERIFY(js("RinneEditor.compass !== null").toBool());
        type("ship");
        QTRY_VERIFY(js("compass.index").toInt() == 0);
        const int x = js("Math.round(compass.startX + compass.side * compass.pitch * 2.5)").toInt();
        const int y = js("Math.round(compass.lineY + 30)").toInt();
        move(x, y);
        QTRY_COMPARE(js("compass.index").toInt(), 2);
        const QString third = ruler().at(2);
        shot("pointed");
        for (int i = 0; i < 4; ++i)
            press(js("compass.side").toInt() > 0 ? Qt::Key_Left : Qt::Key_Right);
        QCOMPARE(js("compass.index").toInt(), 0);   // no further than the first
        move(x + 1, y);
        QTRY_COMPARE(js("compass.index").toInt(), 2);
        click(Qt::LeftButton, x + 1, y);
        QVERIFY(js("RinneEditor.compass === null").toBool());
        QCOMPARE(js("RinneEditor.armed.name").toString(), third);
    }

    // North's ruler hangs over the square, so its card goes over the ruler; near the top of the screen, under it.
    void theCardFindsRoom()
    {
        for (const int y : {540, 240}) {
            js("RinneEditor.compass = null");
            QTRY_VERIFY(!js("compass.visible").toBool());
            click(Qt::RightButton, 960, y);
            move(960, y - 60);
            QTRY_COMPARE(js("compass.rulerFamily").toInt(), 0);
            type("glider");
            shot(QStringLiteral("north-%1").arg(y));
            const QRectF card = js("Qt.rect(compass.card.x, compass.card.y, compass.card.width, compass.card.height)").toRectF();
            QTRY_VERIFY(js("compass.card.visible").toBool());
            QVERIFY(QRectF(0, 0, 1920, 1080).contains(card));
            const double line = js("compass.lineY").toDouble();
            QVERIFY(y == 540 ? card.bottom() < line : card.top() > line);
        }
    }

    // Another rule, with dying cells: the compass lists its patterns, and stamps their dying cells too.
    void patternsOfAnotherRule()
    {
        js("Rinne.rule = Catalogue.rule = 'B2/S345/4'");
        click(Qt::RightButton, 960, 540);
        move(960, 480);   // north: the spaceships
        QTRY_COMPARE(js("compass.rulerFamily").toInt(), 0);
        QCOMPARE(ruler(), QStringList({"Pair", "Wedge", "Arrow"}));
        shot("star-wars-ships");
        type("gun");
        QCOMPARE(ruler(), QStringList({"Turning gun"}));
        press(Qt::Key_Return);
        QCOMPARE(js("RinneEditor.armed.name").toString(), QString("Turning gun"));
        move(1200, 500);
        shot("star-wars-ghost");
        click(Qt::LeftButton, 1200, 500);
        const QString put = QStringLiteral("Rinne.copy('A', 140, 50, 20, 20).split('\\n').slice(1).join('')");
        QTRY_COMPARE(js(put).toString(), QString("A.BA$A.AB$.ABA$.ABA!"));
        press(Qt::Key_Escape);
        for (int i = 0; i < 80; ++i)
            press(Qt::Key_N);
        QTRY_VERIFY(js("Rinne.figures()[0].population").toInt() > 40);
        shot("star-wars");
        hold(Qt::Key_Left, 60);
        QTRY_COMPARE(js(put).toString(), QString("A.BA$A.AB$.ABA$.ABA!"));   // back to the first generation, dying cells too
        js("Rinne.rule = Catalogue.rule = 'B3/S23'");
    }

    // ← goes back over the generations, the edits with them, and holds a world that plays; held, it goes faster; → goes
    // on over the same ones.
    void goesBackInTime()
    {
        const int before = js("Rinne.past('A')").toInt();
        js("Rinne.stamp('x = 3, y = 3\\nbo$2bo$3o!', 'A', 10, 10)");
        for (int i = 0; i < 4; ++i)
            press(Qt::Key_N);
        QTRY_COMPARE(js("Rinne.past('A')").toInt(), before + 4);
        QVERIFY(alive("A", 13, 13));   // the glider, one cell further
        js("RinneEditor.holding = false");
        QVERIFY(js("RinneEditor.seenPlaying").toBool());
        press(Qt::Key_Left);
        QVERIFY(!js("RinneEditor.seenPlaying").toBool());
        for (int i = 0; i < 3; ++i)
            press(Qt::Key_Left);
        QTRY_COMPARE(js("Rinne.past('A')").toInt(), before);
        QVERIFY(alive("A", 11, 10) && !alive("A", 13, 13));
        for (int i = 0; i < 4; ++i)
            press(Qt::Key_Right);
        QTRY_VERIFY(alive("A", 13, 13));

        for (int i = 0; i < 36; ++i)
            press(Qt::Key_N);
        QTRY_COMPARE(js("Rinne.past('A')").toInt(), before + 40);
        press(Qt::Key_Left);
        hold(Qt::Key_Left, 20);   // 1 each up to the 11th, then 2
        QTRY_COMPARE(js("Rinne.past('A')").toInt(), before + 40 - 1 - 11 - 9 * 2);

        hold(Qt::Key_Left, 40);
        QTRY_COMPARE(js("Rinne.past('A')").toInt(), 0);
        press(Qt::Key_Left);
        QCOMPARE(js("said[said.length - 1]").toString(), QString("no earlier generation kept"));
    }

    // The wheel zooms at the pointer, whole cells of the screen, by notches however finely it sends them; back at the
    // usual size, the usual view.
    void zoomsAtThePointer()
    {
        const QPoint under = cellAt(1003, 301);
        QCOMPARE(under, QPoint(125, 37));
        wheel(120, 1003, 301);
        QCOMPARE(js("RinneEditor.cameras.A.px").toInt(), 10);
        QCOMPARE(cellAt(1003, 301), under);
        click(Qt::LeftButton, 1003, 301);   // draws where it points, before the zoom has slid there too
        QTRY_VERIFY(alive("A", 125, 37));
        for (int i = 0; i < 8; ++i)
            wheel(30, 1003, 301);
        QCOMPARE(js("RinneEditor.cameras.A.px").toInt(), 16);
        QCOMPARE(cellAt(1003, 301), under);
        QTRY_COMPARE(js("overlay.px").toDouble(), 16.0);
        shot("zoomed");
        wheel(-360, 1003, 301);
        QVERIFY(camera(0, 0, 0));
        QTRY_VERIFY(!js("overlay.zoomed").toBool());
        wheel(-120, 1003, 301);   // the whole world already
        QVERIFY(camera(0, 0, 0));
        for (int i = 0; i < 20; ++i)
            wheel(120, 1919, 1079);
        QCOMPARE(js("RinneEditor.cameras.A.px").toInt(), 64);
        QCOMPARE(cellAt(1919, 1079), QPoint(239, 134));
        js("RinneEditor.close()");
        QVERIFY(camera(0, 0, 0));
    }

    // Z shows a world bigger than the screen whole, and back; what is drawn there lands on the other screen's part, and
    // Ctrl+Del wipes what is shown.
    void theWholeWorld()
    {
        press(Qt::Key_Z);
        QVERIFY(camera(0, 0, 0));
        QCOMPARE(js("said[said.length - 1]").toString(), QString("the whole world is on this screen"));
        linkB();
        js("Rinne.soupAt('A', 20, 20, 100, 60); Rinne.stamp(Catalogue.pattern('classics/gosper-glider-gun')?.rle ?? '', 'B', 60, 30)");
        press(Qt::Key_Z);
        QVERIFY(camera(4, 0, 270));
        QTRY_COMPARE(js("overlay.px").toDouble(), 4.0);
        shot("whole");
        click(Qt::LeftButton, (240 + 100) * 4 + 2, 270 + 50 * 4 + 1);
        QTRY_VERIFY(alive("B", 100, 50));
        press(Qt::Key_Delete, Qt::ControlModifier);
        QTRY_COMPARE(js("Rinne.figures()[0].population").toInt(), 0);
        press(Qt::Key_Z, Qt::ControlModifier);
        QTRY_VERIFY(alive("B", 100, 50));
        press(Qt::Key_Z);
        QVERIFY(camera(0, 0, 0));
        press(Qt::Key_Delete, Qt::ControlModifier);   // A's part only
        QTest::qWait(50);
        QVERIFY(alive("B", 100, 50));
        press(Qt::Key_Z);
        js("Rinne.screens = Quickshell.screens");   // another layout: another world, seen as usual
        QVERIFY(camera(0, 0, 0));
    }

    // Zoomed out, a screen shows more than its world: there is nothing to draw on there, and a selection stops at the edge.
    void besideTheWorld()
    {
        linkB();
        press(Qt::Key_Z);
        QVERIFY(camera(4, 0, 270));
        move(400, 100);
        QVERIFY(js("RinneEditor.pointer === null").toBool());
        click(Qt::LeftButton, 400, 100);
        js("RinneEditor.arm({ id: '', name: 'block', rle: 'x = 2, y = 2\\n2o$2o!' })");
        click(Qt::LeftButton, 400, 100);
        press(Qt::Key_Escape);
        // a stroke out of the world by its top edge and in again further: two pieces, nothing between them
        QTest::mousePress(m_view.get(), Qt::LeftButton, Qt::NoModifier, QPoint(402, 282));
        for (const QPoint p : {QPoint(402, 274), QPoint(402, 200), QPoint(502, 200), QPoint(502, 274), QPoint(502, 282)})
            move(p.x(), p.y());
        QTest::mouseRelease(m_view.get(), Qt::LeftButton, Qt::NoModifier, QPoint(502, 282));
        QTRY_VERIFY(alive("A", 125, 3));
        QCOMPARE(js("Rinne.figures()[0].population").toInt(), 6);
        QVERIFY(alive("A", 100, 1) && alive("A", 100, 3) && alive("A", 125, 1));
        press(Qt::Key_Z, Qt::ControlModifier);   // one edit
        QTRY_COMPARE(js("Rinne.figures()[0].population").toInt(), 0);

        QTest::mousePress(m_view.get(), Qt::LeftButton, Qt::ControlModifier, QPoint(402, 100));
        move(442, 282);
        QTest::mouseRelease(m_view.get(), Qt::LeftButton, Qt::ControlModifier, QPoint(442, 282));
        const QVariantMap s = js("RinneEditor.selection").toMap();
        QCOMPARE(QRect(s.value("x").toInt(), s.value("y").toInt(), s.value("w").toInt(), s.value("h").toInt()), QRect(100, 0, 11, 4));
    }

    // The middle button, or two fingers, move over the world, to its edges and no further; a middle click still flips.
    void movesOverTheWorld()
    {
        linkB();
        js("RinneEditor.arm({ id: '', name: 'glider', rle: 'x = 3, y = 3\\nbo$2bo$3o!' })");
        QTest::mousePress(m_view.get(), Qt::MiddleButton, Qt::NoModifier, QPoint(960, 540));
        move(958, 540);   // not yet
        QVERIFY(camera(0, 0, 0));
        move(760, 500);
        QVERIFY(camera(8, -200, 0));   // (as high as the screen: nothing to go to up or down)
        QCOMPARE(js("overlay.ox").toDouble(), -200.0);   // at once
        QTest::mouseRelease(m_view.get(), Qt::MiddleButton, Qt::NoModifier, QPoint(760, 500));
        QCOMPARE(js("RinneEditor.symmetry").toInt(), 0);
        click(Qt::MiddleButton, 760, 500);
        QCOMPARE(js("RinneEditor.symmetry").toInt(), 4);
        QVERIFY(camera(8, -200, 0));

        wheel(120, 760, 500);   // armed: a turn; with Ctrl the zoom
        QCOMPARE(js("RinneEditor.symmetry").toInt(), 7);
        QVERIFY(camera(8, -200, 0));
        wheel(120, 760, 500, Qt::ControlModifier);
        QCOMPARE(js("RinneEditor.cameras.A.px").toInt(), 10);
        wheel(-120, 760, 500, Qt::ControlModifier);
        QVERIFY(camera(8, -200, 0));

        press(Qt::Key_Escape);
        fingers(QPoint(-5000, 0), 760, 500);
        QVERIFY(camera(8, -1920, 0));
        fingers(QPoint(5000, 0), 760, 500);
        QVERIFY(camera(0, 0, 0));
    }
};

QTEST_MAIN(TestEditor)
#include "tst_editor.moc"
