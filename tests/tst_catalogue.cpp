// The catalogue: every pattern of every source as its index says (run under its rule: still, its period, its speed, a
// gun that grows, a methuselah that lives, diehard that dies at 130), none of them twice, the families in the
// compass's order and each in its own order, the rule filter, the Kira patterns at the head of "Yours", saving to
// yours.
#include "Catalogue.h"
#include "Pattern.h"
#include "World.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QSet>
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

// A pattern's cells the same way whichever way it is turned or mirrored.
QByteArray canonical(const Pattern &p)
{
    QByteArray best;
    for (int s = 0; s < 8; ++s) {
        const Pattern t = p.transformed(s).trimmed();
        QByteArray form = QByteArray::number(t.width) + 'x' + QByteArray::number(t.height) + ':';
        form.append(reinterpret_cast<const char *>(t.cells.data()), qsizetype(t.cells.size()));
        if (best.isEmpty() || form < best)
            best = form;
    }
    return best;
}

QStringList patternsOf(const Catalogue &c, const QString &family)
{
    for (const QVariant &f : c.families())
        if (f.toMap().value("id").toString() == family) {
            QStringList names;
            for (const QVariant &p : f.toMap().value("patterns").toList())
                names << p.toMap().value("name").toString();
            return names;
        }
    return {};
}

} // namespace

class TestCatalogue : public QObject {
    Q_OBJECT

private slots:
    void sourcesAreWhatTheySay_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QJsonObject>("check");
        const QDir root(RINNE_PATTERNS);
        for (const QString &source : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
            QFile f(root.filePath(source + "/index.json"));
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QJsonArray list = QJsonDocument::fromJson(f.readAll()).object().value("patterns").toArray();
            QVERIFY(!list.isEmpty());
            for (const QJsonValue &v : list) {
                const QJsonObject o = v.toObject();
                QTest::newRow(qPrintable(source + "/" + o.value("file").toString()))
                    << root.filePath(source + "/" + o.value("file").toString()) << o.value("check").toObject();
            }
        }
    }

    // On a world wide enough that nothing it sends out comes round again within the check.
    void sourcesAreWhatTheySay()
    {
        QFETCH(QString, file);
        QFETCH(QJsonObject, check);
        const Pattern p = readFile(file);
        Rule rule;
        QVERIFY(Rule::parse(p.rule, rule));
        QCOMPARE(p.rule, rule.text());   // in its one spelling
        QCOMPARE(rule == Rule::conway(), !file.contains("/rules/"));
        if (check.isEmpty())
            return;   // too long to check here (a period over 600, over 3000 cells): trusted to the source
        const int steps = check.value("period").toInt() + check.value("grows").toInt() + check.value("lives").toInt()
            + check.value("dies").toInt();
        const int margin = 32 + (check.contains("period") ? 0 : steps / 2);
        const int side = std::max(p.width, p.height) + 2 * margin;
        World w(side, side);
        w.setRule(rule);
        w.stamp(p, margin, margin);
        const Pattern start = w.toPattern();
        if (check.contains("period")) {
            const int period = check.value("period").toInt();
            const int dx = check.value("dx").toInt(), dy = check.value("dy").toInt();
            World moved(side, side);
            moved.setRule(rule);
            moved.stamp(p, margin + dx, margin + dy);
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

    // No pattern is listed twice, turned or mirrored (the importer leaves out what an earlier source has); each rule named
    // in the settings has some.
    void noPatternTwice_data()
    {
        QTest::addColumn<int>("least");
        QTest::newRow("B3/S23") << 370;
        for (const char *rule : {"B36/S23", "B3678/S34678", "B368/S245", "B36/S125", "B2/S/3", "B2/S345/4", "B2/S2/25", "B234/S2/5"})
            QTest::newRow(rule) << 3;
        QTest::newRow("B13/S2/21") << 1;
    }
    void noPatternTwice()
    {
        QFETCH(int, least);
        QTemporaryDir yours;
        Catalogue c;
        c.setYoursDir(yours.path());
        c.setDirs({RINNE_PATTERNS});
        c.setRule(QTest::currentDataTag());
        QHash<QByteArray, QString> seen;
        for (const QVariant &f : c.families()) {
            for (const QVariant &v : f.toMap().value("patterns").toList()) {
                const QVariantMap e = v.toMap();
                if (e.value("id").toString().startsWith("kira/"))
                    continue;
                Pattern p;
                QVERIFY(readPattern(e.value("rle").toString().toStdString(), p));
                const QByteArray form = canonical(p);
                QVERIFY2(!seen.contains(form), qPrintable(e.value("id").toString() + " is " + seen.value(form)));
                seen.insert(form, e.value("id").toString());
            }
        }
        QVERIFY(seen.size() >= least);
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
        QCOMPARE(first.size(), 5);   // the four texts and the real line
        QCOMPARE(first.at(4).toMap().value("id").toString(), QString("kira/real-line"));
        QCOMPARE(first.at(4).toMap().value("width").toInt(), 33);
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

    // Each family in its own order.
    void familiesInTheirOrder()
    {
        QTemporaryDir yours;
        Catalogue c;
        c.setYoursDir(yours.path());
        c.setDirs({RINNE_PATTERNS});
        auto before = [&](const QString &family, const QString &a, const QString &b) {
            const QStringList names = patternsOf(c, family);
            QVERIFY2(names.contains(a) && names.contains(b), qPrintable(family + ": " + a + ", " + b));
            QVERIFY2(names.indexOf(a) < names.indexOf(b), qPrintable(family + ": " + a + " before " + b));
        };
        before("spaceships", "Lightweight spaceship", "Glider");      // c/2 before c/4
        before("spaceships", "Lightweight spaceship", "Heavyweight spaceship");   // then by population
        before("spaceships", "Glider", "Copperhead");                 // c/4 before c/10
        before("guns", "Gosper glider gun", "Simkin glider gun");     // p30 before p120
        before("methuselahs", "Diehard", "R-pentomino");              // 130 before 1103
        before("methuselahs", "R-pentomino", "Acorn");                // 1103 before 5206
        before("still", "Eater 1", "Block");                          // the eaters first
        before("still", "Block", "Pond");                             // then by population
        before("oscillators", "Blinker", "Pulsar");                   // p2 before p3
        before("oscillators", "Pulsar", "Pentadecathlon");            // p3 before p15
    }

    // Only the patterns of the world's rule; the Kira patterns go with any.
    void onlyTheRulesPatterns()
    {
        QTemporaryDir yours;
        QFile f(yours.filePath("highlife.rle"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("#N Replicator\nx = 5, y = 5, rule = B36/S23\n2b3o$bo2bo$o3bo$o2bo$3o!\n");
        f.close();
        Catalogue c;
        c.setYoursDir(yours.path());
        c.setDirs({RINNE_PATTERNS});
        QCOMPARE(c.rule(), QString("B3/S23"));
        QVERIFY(patternsOf(c, "spaceships").contains("Glider"));
        QVERIFY(!patternsOf(c, "yours").contains("Replicator"));
        c.setRule("b36/s23");
        QCOMPARE(c.rule(), QString("B36/S23"));
        QCOMPARE(patternsOf(c, "spaceships"), QStringList({"Glider"}));   // HighLife's own
        QVERIFY(patternsOf(c, "yours").contains("Replicator"));
        QVERIFY(patternsOf(c, "yours").contains("Kira Linux (sign)"));
        QCOMPARE(c.pattern("classics/glider").value("name").toString(), QString("Glider"));   // still found by id
        c.setRule("");
        QVERIFY(patternsOf(c, "spaceships").contains("Glider"));
        QVERIFY(patternsOf(c, "yours").contains("Replicator"));
        QCOMPARE(Catalogue::normalRule("23/3"), QString("B3/S23"));
        QVERIFY(c.ship().isEmpty());
        c.setRule("B3/S23");
        QCOMPARE(c.size(c.ship()), QSize(3, 3));
        c.setRule("/2/3");
        QCOMPARE(c.rule(), QString("B2/S/3"));
        QCOMPARE(c.size(c.ship()), QSize(2, 2));
        QCOMPARE(Catalogue::normalRule(" 345/2/4 "), QString("B2/S345/4"));
        QCOMPARE(Catalogue::normalRule("WireWorld"), QString());
    }

    // By id, else by name in any case (what IPC stamp takes).
    void findsByName()
    {
        QTemporaryDir yours;
        Catalogue c;
        c.setYoursDir(yours.path());
        c.setDirs({RINNE_PATTERNS});
        QCOMPARE(c.pattern("glider").value("id").toString(), QString("classics/glider"));
        QCOMPARE(c.pattern("COPPERHEAD").value("family").toString(), QString("spaceships"));
        QVERIFY(c.pattern("no such pattern").isEmpty());
        c.setRule("B2/S345/4");
        QCOMPARE(c.pattern("pair").value("id").toString(), QString("rules/star-wars-pair"));   // the world's rule first
        QCOMPARE(c.pattern("copperhead").value("name").toString(), QString("Copperhead"));   // then any
    }

    // Typed in the compass: the closest name first, then the groups and families, then the descriptions.
    void searches()
    {
        QTemporaryDir yours;
        Catalogue c;
        c.setYoursDir(yours.path());
        c.setDirs({RINNE_PATTERNS});
        auto names = [&](const QString &query, const QString &family = {}) {
            QStringList out;
            for (const QVariant &p : c.search(query, family))
                out << p.toMap().value("name").toString();
            return out;
        };
        QCOMPARE(names("copper"), QStringList({"Copperhead"}));        // (the Fireship's description names it too)
        QCOMPARE(names("GLIDER").first(), QString("Glider"));          // the name itself, any case
        QCOMPARE(names("r-pent").first(), QString("R-pentomino"));
        QCOMPARE(names("r pent").first(), QString("R-pentomino"));
        const QStringList guns = names("glider gun");                  // every word, wherever it is
        QVERIFY(guns.contains("Gosper glider gun") && guns.contains("Simkin glider gun"));
        QVERIFY(!guns.contains("Glider"));
        const QStringList p3 = names("p3", "oscillators");             // a group: exactly that one first
        QVERIFY(p3.contains("Pulsar"));
        for (const QVariant &p : c.search("p3", "oscillators").mid(0, 5))
            QCOMPARE(p.toMap().value("group").toString(), QString("p3"));
        QCOMPARE(names("guns").size(), patternsOf(c, "guns").size());  // a family by its name
        QVERIFY(names("corderman").contains("Switch engine"));         // what is said about it, when no name fits
        for (const QVariant &p : c.search("pul", "oscillators"))       // a family's own
            QCOMPARE(p.toMap().value("family").toString(), QString("oscillators"));
        QVERIFY(names("glider gun", "oscillators").contains("Gosper glider gun"));   // it has none named so
        QVERIFY(names("").isEmpty());
        QVERIFY(names("no such pattern").isEmpty());
        QVERIFY(names("z").size() < 20);                               // one letter: the names only
        c.setRule("B36/S23");
        QCOMPARE(names("glider"), QStringList({"Glider"}));            // the world's rule only, as the compass
    }

    // Plaintext files work in yours too; the newest file comes first after the Kira patterns.
    void yoursNewestFirst()
    {
        QTemporaryDir yours;
        auto write = [&](const QString &name, const QByteArray &text, int age) {
            QFile f(yours.filePath(name));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(text);
            QVERIFY(f.setFileTime(QDateTime::currentDateTime().addSecs(-age), QFileDevice::FileModificationTime));
        };
        write("old.rle", "#N Old\nx = 2, y = 2\n2o$2o!\n", 600);
        write("new.cells", "!Name: New\nOO\nOO\n", 10);
        Catalogue c;
        c.setYoursDir(yours.path());
        c.setDirs({});
        const QStringList names = patternsOf(c, "yours");
        QCOMPARE(names.mid(names.size() - 2), QStringList({"New", "Old"}));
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
