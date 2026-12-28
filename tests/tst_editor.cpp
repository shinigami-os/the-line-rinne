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
    void move(int x, int y) { QTest::mouseMove(m_view.get(), QPoint(x, y)); }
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
        js("RinneEditor.close(); RinneEditor.openOn('A')");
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
};

QTEST_MAIN(TestEditor)
#include "tst_editor.moc"
