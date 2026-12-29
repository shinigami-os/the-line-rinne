// The add-on in the shell, with a stand-in for The Line's interface and for what only the quickshell program has
// (tests/stubs): when the worlds run and which picture draws them, unlocked, locked and on battery; what a toast and the
// music drop in; the compass held open from the bare desktop.
#include <QGuiApplication>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickView>
#include <QtTest>

class TestShell : public QObject {
    Q_OBJECT

private:
    std::unique_ptr<QQuickView> m_view;

    QVariant js(const char *code)
    {
        QQmlExpression e(qmlContext(m_view->rootObject()), m_view->rootObject(), QLatin1String(code));
        const QVariant v = e.evaluate();
        if (e.hasError())
            qWarning("%s", qPrintable(e.error().toString()));
        return v;
    }
    int cells() { return js("Rinne.figures()[0].population").toInt(); }
    // The bars go from low to high: a hit.
    void hit()
    {
        js("line.bars = Array(64).fill(0.1); line.bars = Array(64).fill(0.6)");
    }

private slots:
    void initTestCase()
    {
        m_view = std::make_unique<QQuickView>();
        m_view->engine()->addImportPath(QStringLiteral(RINNE_STUBS));
        m_view->engine()->addImportPath(QCoreApplication::applicationDirPath());
        m_view->setSource(QUrl::fromLocalFile(QStringLiteral(RINNE_SHELL)));
        if (m_view->status() != QQuickView::Ready)
            QSKIP("the add-on does not load here (The Line's kit, TheLine.Ui, is needed)");
        m_view->create();
        js("Catalogue.dirs = ['" RINNE_PATTERNS "']");
    }

    void init()
    {
        js("line.locked = false; line.onBattery = false; RinneEditor.close();"
           "RinneConfig.set('lockPlay', false); RinneConfig.set('music', true); RinneConfig.set('battery', 'pause');"
           "RinneConfig.set('speed', 10); Rinne.clear()");
        QTRY_COMPARE(cells(), 0);
        QTest::qWait(250);   // a hit is not heard so soon after another
    }

    void standsStillBehindTheLock()
    {
        QVERIFY(js("Rinne.playing && desktop.drawing && !lock.drawing && !curtain.drawing").toBool());
        QCOMPARE(js("Rinne.speed").toInt(), 10);
        js("line.locked = true");
        QVERIFY(js("!Rinne.playing && !desktop.drawing && !lock.drawing && !curtain.drawing").toBool());
    }

    // The setting: the lock's own picture draws it, slowly; not the desktop's under it, nor the hidden one.
    void goesOnBehindTheLock()
    {
        js("RinneConfig.set('lockPlay', true)");
        QVERIFY(js("desktop.drawing && !lock.drawing").toBool());
        js("line.locked = true");
        QVERIFY(js("Rinne.playing && !desktop.drawing && lock.drawing && !curtain.drawing").toBool());
        QCOMPARE(js("Rinne.speed").toInt(), 3);
        QTRY_VERIFY(js("Rinne.figures()[0].running").toBool());
        js("RinneConfig.set('speed', 2)");   // slower already
        QCOMPARE(js("Rinne.speed").toInt(), 2);
        js("line.onBattery = true");
        QVERIFY(!js("Rinne.playing").toBool());
        js("RinneConfig.set('battery', 'keep')");
        QVERIFY(js("Rinne.playing").toBool());
        js("line.locked = false; RinneConfig.set('speed', 9); RinneConfig.set('battery', 'slow')");
        QVERIFY(js("Rinne.playing && desktop.drawing && !lock.drawing").toBool());
        QCOMPARE(js("Rinne.speed").toInt(), 5);
    }

    void aToastSendsAGlider()
    {
        js("line.toastShown('nowhere'); line.toastShown('A')");
        QTRY_COMPARE(cells(), 5);
        js("Rinne.undo('A')");   // nobody drew it
        QTest::qWait(50);
        QCOMPARE(cells(), 5);
    }

    void theMusicDropsLife()
    {
        js("RinneConfig.set('music', false)");
        hit();
        js("RinneConfig.set('music', true); RinneEditor.openOn('A')");
        hit();
        QTest::qWait(300);
        QCOMPARE(cells(), 0);
        js("RinneEditor.close()");
        QTRY_VERIFY((hit(), cells() > 0));
    }

    // The press stays the wallpaper's: the compass drawn over it follows the pointer and the wheel, and takes no input.
    // Let go, the pattern under the pointer is armed; a click stamps it, the right button drops it.
    void theCompassHeldOnTheDesktop()
    {
        QTest::mousePress(m_view.get(), Qt::RightButton, Qt::NoModifier, QPoint(960, 540));
        QVERIFY(js("overlay.compassHere && !overlay.wantsInput && !overlay.wantsKeys").toBool());
        QTest::mouseMove(m_view.get(), QPoint(1000, 500));
        QCOMPARE(js("overlay.compass.family").toInt(), 1);   // the north-east: the guns
        QTest::mouseMove(m_view.get(), QPoint(1076, 424));   // out of the square: their ruler
        QTRY_COMPARE(js("overlay.compass.rulerFamily").toInt(), 1);
        QTest::mouseMove(m_view.get(), QPoint(1312, 490));
        QTRY_COMPARE(js("overlay.compass.chosen()?.name").toString(), QString("Gosper glider gun"));
        js("RinneEditor.compassScroll(-1); RinneEditor.compassScroll(1)");
        const QString next = js("overlay.compass.chosen().name").toString();
        QVERIFY(next != "Gosper glider gun");
        QTest::qWait(200);   // (a quick click leaves the compass open)
        QTest::mouseRelease(m_view.get(), Qt::RightButton, Qt::NoModifier, QPoint(1312, 490));
        QVERIFY(js("RinneEditor.compass === null").toBool());
        QCOMPARE(js("RinneEditor.armed.name").toString(), next);

        QTest::mouseClick(m_view.get(), Qt::LeftButton, Qt::NoModifier, QPoint(960, 540));
        QTRY_VERIFY(cells() > 0);
        QTest::mouseClick(m_view.get(), Qt::RightButton, Qt::NoModifier, QPoint(960, 540));
        QVERIFY(js("RinneEditor.armed === null && RinneEditor.compass === null").toBool());
    }
};

QTEST_MAIN(TestShell)
#include "tst_shell.moc"
