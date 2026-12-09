// The catalogue: the classics as written (each one checked against what it is: still, its period, its speed, a gun that
// grows, a methuselah that lives, diehard that dies at 130), the Kira patterns at the head of "Yours", saving to yours,
// the families in the compass's order.
#include "Catalogue.h"
#include "Pattern.h"
#include "World.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

using namespace rinne;

namespace {

Pattern readFile(const QString &path)
{
    QFile f(path);
    Pattern p;
    if (!f.open(QIODevice::ReadOnly) || !readPattern(f.readAll().toStdString(), p))
        qFatal("cannot read %s", qPrintable(path));
    return p;
}

} // namespace

class TestCatalogue : public QObject {
    Q_OBJECT

private slots:
    void classicsAreWhatTheySay_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QJsonObject>("check");
        QFile f(RINNE_PATTERNS "/classics/index.json");
        QVERIFY(f.open(QIODevice::ReadOnly));
        for (const QJsonValue &v : QJsonDocument::fromJson(f.readAll()).object().value("patterns").toArray()) {
            const QJsonObject o = v.toObject();
            QTest::newRow(qPrintable(o.value("name").toString())) << o.value("file").toString() << o.value("check").toObject();
        }
    }

    void classicsAreWhatTheySay()
    {
        QFETCH(QString, file);
        QFETCH(QJsonObject, check);
        const Pattern p = readFile(RINNE_PATTERNS "/classics/" + file);
        World w(200, 200);
        w.stamp(p, 90, 90);
        const Pattern start = w.toPattern();
        if (check.contains("period")) {
            const int period = check.value("period").toInt();
            const int dx = check.value("dx").toInt(), dy = check.value("dy").toInt();
            World moved(200, 200);
            moved.stamp(p, 90 + dx, 90 + dy);
            for (int i = 1; i <= period; ++i) {
                w.step();
                const bool back = w.toPattern().sameCells(moved.toPattern());
                QCOMPARE(back, i == period);   // exactly that period, moved by (dx, dy)
            }
        } else if (check.contains("grows")) {
            for (int i = 0; i < check.value("grows").toInt(); ++i)
                w.step();
            QVERIFY(w.population() > start.population() + 10);
        } else if (check.contains("lives")) {
            for (int i = 0; i < check.value("lives").toInt(); ++i)
                w.step();
            QVERIFY(w.population() > 0);
        } else if (check.contains("dies")) {
            const int dies = check.value("dies").toInt();
            for (int i = 1; i < dies; ++i)
                w.step();
            QVERIFY(w.population() > 0);
            w.step();
            QCOMPARE(w.population(), 0);
        } else {
            QFAIL("no check");
        }
    }

    void familiesInTheCompassOrder()
    {
        QTemporaryDir yours;
        Catalogue c;
        c.setYoursDir(yours.path());
        c.setDirs({RINNE_PATTERNS});
        QStringList ids;
        for (const QVariant &f : c.families())
            ids << f.toMap().value("id").toString();
        QCOMPARE(ids, QStringList({"spaceships", "guns", "puffers", "growth", "methuselahs", "yours", "still", "oscillators"}));
        const QVariantMap glider = c.pattern("classics/glider");
        QCOMPARE(glider.value("name").toString(), QString("Glider"));
        QCOMPARE(glider.value("group").toString(), QString("c/4"));
        QCOMPARE(glider.value("width").toInt(), 3);
        Pattern p;
        QVERIFY(readPattern(glider.value("rle").toString().toStdString(), p));
        QCOMPARE(p.population(), 5);
    }

    // "Yours" starts with the Kira patterns; a saved pattern follows them, under a unique name.
    void yoursStartsWithKira()
    {
        QTemporaryDir yours;
        Catalogue c;
        c.setYoursDir(yours.path());
        c.setDirs({});
        const QVariantList first = c.families().at(5).toMap().value("patterns").toList();
        QVERIFY(first.size() >= 7);
        QCOMPARE(first.at(0).toMap().value("id").toString(), QString("kira/kira-linux-sign"));
        QCOMPARE(first.at(0).toMap().value("group").toString(), QString("Kira"));
        const QString a = c.saveYours("My glider", "x = 3, y = 3\nbo$2bo$3o!");
        const QString b = c.saveYours("My glider", "x = 3, y = 3\nbo$2bo$3o!");
        QCOMPARE(a, QString("yours/my-glider"));
        QCOMPARE(b, QString("yours/my-glider-2"));
        QCOMPARE(c.pattern(a).value("name").toString(), QString("My glider"));
        const QVariantList all = c.families().at(5).toMap().value("patterns").toList();
        QCOMPARE(all.size(), first.size() + 2);
        QCOMPARE(all.last().toMap().value("group").toString(), QString("saved"));
        QVERIFY(c.saveYours("nothing", "not a pattern").isEmpty());
    }

    void textInTheKiraFont()
    {
        Catalogue c;
        Pattern sign, burning;
        QVERIFY(readPattern(c.text("Rinne", "sign").toStdString(), sign));
        QVERIFY(readPattern(c.text("Rinne", "burning").toStdString(), burning));
        QCOMPARE(sign.name, std::string("Rinne"));
        QVERIFY(sign.width > burning.width);   // 2x2 blocks on a 4-cell pitch
        World w(sign.width + 4, sign.height + 4);
        w.stamp(sign, 2, 2);
        const Pattern before = w.toPattern();
        w.step();
        QVERIFY(w.toPattern().sameCells(before));   // the sign is still
        QVERIFY(c.text("~~~", "sign").isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestCatalogue)
#include "tst_catalogue.moc"
