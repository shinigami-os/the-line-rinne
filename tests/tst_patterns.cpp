// Patterns: the RLE and plaintext readers and writer, the symmetries, what bad input does, the Kira font, and the small
// spaceship of each rule.
#include "Font.h"
#include "Pattern.h"
#include "Ship.h"
#include "World.h"

#include <QtTest>
#include <random>

using namespace rinne;

namespace {

const char *RPentomino = "x = 3, y = 3, rule = B3/S23\nb2o$2ob$bo!";

// The pattern in a world with room around it, one generation later: unchanged?
bool stillAfterOneStep(const Pattern &p)
{
    World w(p.width + 8, p.height + 8);
    w.stamp(p, 4, 4);
    const Pattern before = w.toPattern();
    w.step();
    return w.toPattern().cells == before.cells;
}

} // namespace

class TestPatterns : public QObject {
    Q_OBJECT

private slots:
    void readsRle()
    {
        Pattern p;
        QVERIFY(readRle("#N Glider\n#C the smallest spaceship\n#O someone\nx = 3, y = 3, rule = B3/S23\nbo$2bo$3o!\n", p));
        QCOMPARE(p.name, std::string("Glider"));
        QCOMPARE(p.rule, std::string("B3/S23"));
        QCOMPARE(p.comments.size(), size_t(2));
        QCOMPARE(p.width, 3);
        QCOMPARE(p.height, 3);
        QCOMPARE(p.cells, (std::vector<uint8_t> {0, 1, 0, 0, 0, 1, 1, 1, 1}));
        // runs, several rows at once, a body over two lines, no '!'
        QVERIFY(readRle("x = 4, y = 4\n2o$\n2$3bo", p));
        QCOMPARE(p.population(), 3);
        QVERIFY(p.at(3, 3));
    }

    void refusesBadRle()
    {
        Pattern p;
        QVERIFY(!readRle("bo$2bo$3o!", p));                      // no header
        QVERIFY(!readRle("x = 3, y = 3\nbo$2bz$3o!", p));        // an unknown tag
        QVERIFY(!readRle("x = 3, y = 3\n4o!", p));               // a run past the width
        QVERIFY(!readRle("x = 3, y = 2\no$o$o!", p));            // a row past the height
        QVERIFY(!readRle("x = 100000, y = 100000\no!", p));      // too big
        QVERIFY(!readRle("x = 3, y = 3\n99999999999o!", p));     // a run count that overflows
        QVERIFY(!readRle("x = -3, y = 3\no!", p));
        QVERIFY(!readRle("y = 3\no!", p));
    }

    // The letters of the rules with states, as Golly writes them.
    void dyingCells()
    {
        Pattern p;
        QVERIFY(readRle("x = 4, y = 2, rule = 23/3/60\n.AB2C$pApXqAo!", p) == false);   // a run past the width
        QVERIFY(readRle("x = 5, y = 2, rule = 23/3/60\n.AB2C$pApXqAbo!", p));
        QCOMPARE(p.cells, (std::vector<uint8_t> {0, 1, 2, 3, 3, 25, 48, 49, 0, 1}));
        QCOMPARE(p.population(), 2);
        Pattern back;
        QVERIFY(readRle(writeRle(p), back));
        QVERIFY(back.sameCells(p));
        QCOMPARE(back.rule, p.rule);
        QVERIFY(p.transformed(1).at(1, 0) == 0 && p.transformed(1).at(0, 0) == 25);
        QVERIFY(readRle("x = 5, y = 3, rule = /2/3\n$2.2B!", p));
        QVERIFY(p.trimmed().width == 2 && p.trimmed().height == 1);   // dying cells are part of it
        // without a dying cell the usual letters, whatever the rule
        QVERIFY(readRle("x = 3, y = 1, rule = /2/3\nA.A!", p));
        QVERIFY(writeRle(p).find("obo!") != std::string::npos);
        // a state the rule does not have, a rule that is not one of these, a prefix with no letter
        QVERIFY(!readRle("x = 2, y = 1, rule = /2/3\nAC!", p));
        QVERIFY(!readRle("x = 2, y = 1\nAB!", p));
        QVERIFY(!readRle("x = 2, y = 1, rule = WireWorld\nAB!", p));
        QVERIFY(!readRle("x = 2, y = 1, rule = 23/3/60\nApo!", p));
        QVERIFY(!readRle("x = 2, y = 1, rule = 23/3/60\nAp", p));
    }

    void writesWhatItReads()
    {
        Pattern r;
        QVERIFY(readRle(RPentomino, r));
        Pattern back;
        QVERIFY(readRle(writeRle(r), back));
        QVERIFY(back.sameCells(r));

        std::mt19937 rng(3);
        for (int i = 0; i < 200; ++i) {
            Pattern p;
            p.width = 1 + int(rng() % 90);   // past 70 columns: the writer wraps its lines
            p.height = 1 + int(rng() % 40);
            p.cells.resize(size_t(p.width) * p.height);
            for (auto &c : p.cells)
                c = rng() % 3 == 0;
            Pattern q;
            QVERIFY(readRle(writeRle(p), q));
            // the writer leaves trailing empty rows and columns to the header: same size, same cells
            QVERIFY(q.sameCells(p));
        }
    }

    void readsPlaintext()
    {
        Pattern p;
        QVERIFY(readPlaintext("!Name: Glider\n!a comment\n.O.\n..O\nOOO\n", p));
        QCOMPARE(p.name, std::string("Glider"));
        QCOMPARE(p.population(), 5);
        QVERIFY(readPlaintext("O\n\n...O\n", p));   // an empty row inside, rows of different lengths
        QCOMPARE(p.width, 4);
        QCOMPARE(p.height, 3);
        QVERIFY(!readPlaintext(".O.\n.X.\n", p));
    }

    void readPatternTellsTheFormatsApart()
    {
        Pattern p;
        QVERIFY(readPattern("\n!Name: blinker\nOOO\n", p));
        QCOMPARE(p.width, 3);
        QVERIFY(readPattern("#N blinker\nx = 3, y = 1\n3o!", p));
        QCOMPARE(p.name, std::string("blinker"));
        QVERIFY(!readPattern("", p));
    }

    void symmetries()
    {
        Pattern r;
        QVERIFY(readRle(RPentomino, r));
        // the R-pentomino has no symmetry at all: its 8 images are all different
        for (int a = 0; a < 8; ++a)
            for (int b = a + 1; b < 8; ++b)
                QVERIFY(!r.transformed(a).sameCells(r.transformed(b)));
        Pattern turned = r;
        for (int i = 0; i < 4; ++i)
            turned = turned.transformed(1);
        QVERIFY(turned.sameCells(r));
        QVERIFY(r.transformed(4).transformed(4).sameCells(r));
        Pattern wide = Pattern::line(5);
        QCOMPARE(wide.transformed(1).width, 1);
        QCOMPARE(wide.transformed(1).height, 5);
    }

    void trims()
    {
        Pattern p;
        QVERIFY(readPlaintext("....\n.O..\n..O.\n....\n", p));
        const Pattern t = p.trimmed();
        QCOMPARE(t.width, 2);
        QCOMPARE(t.height, 2);
        QCOMPARE(Pattern().trimmed().width, 0);
    }

    // Whatever arrives (a corrupt file, a paste from anywhere), the readers never crash and never claim too much.
    void randomBytesAreHarmless()
    {
        std::mt19937 rng(11);
        const std::string alphabet = "0123456789bo$!xy=,# \n.OA*\rrule";
        for (int i = 0; i < 5000; ++i) {
            std::string text;
            const int n = int(rng() % 200);
            if (i % 2)
                text = "x = " + std::to_string(rng() % 50) + ", y = " + std::to_string(rng() % 50) + "\n";
            for (int k = 0; k < n; ++k)
                text += i % 3 == 0 ? char(rng() % 256) : alphabet[rng() % alphabet.size()];
            Pattern p;
            if (readPattern(text, p)) {
                QVERIFY(int64_t(p.width) * p.height <= MaxCells);
                QCOMPARE(p.cells.size(), size_t(p.width) * p.height);
            }
        }
    }

    // ------------------------------------------------------------ the Kira font

    void signTextIsAStillLife()
    {
        for (const char *text : {"KIRA LINUX", "THE LINE", "Rinne 2026"}) {
            const Pattern p = textPattern(text, TextStyle::Sign);
            QVERIFY(p.population() > 0);
            QVERIFY2(stillAfterOneStep(p), text);
        }
        QVERIFY(stillAfterOneStep(textPattern(fontCharacters(), TextStyle::Sign)));
    }

    // Every pair of characters side by side, and every character above every other: still, whatever touches what.
    void everyPairOfSignGlyphsIsStill()
    {
        const std::string chars = fontCharacters();
        for (const char a : chars) {
            for (const char b : chars) {
                const std::string side = std::string(1, a) + b, above = std::string(1, a) + "\n" + b;
                for (const std::string &t : {side, above}) {
                    const Pattern p = textPattern(t, TextStyle::Sign);
                    if (p.population() > 0)
                        QVERIFY2(stillAfterOneStep(p), t.c_str());
                }
            }
        }
    }

    void burningTextBurns()
    {
        QVERIFY(!stillAfterOneStep(textPattern("KIRA LINUX", TextStyle::Burning)));
        const Pattern one = textPattern("KIRA", TextStyle::Burning, 1), two = textPattern("KIRA", TextStyle::Burning, 2);
        QCOMPARE(two.width, one.width * 2);
        QCOMPARE(two.height, one.height * 2);
    }

    void unknownCharactersAreSkipped()
    {
        QVERIFY(textPattern("K\xe2\x82\xac" "A~", TextStyle::Sign).sameCells(textPattern("KA", TextStyle::Sign)));
        QVERIFY(textPattern("kira", TextStyle::Burning).sameCells(textPattern("KIRA", TextStyle::Burning)));
        QCOMPARE(textPattern("~~~", TextStyle::Sign).population(), 0);
    }

    // The methuselahs Add life uses: five of them, each still alive and changing after 100 generations alone.
    void shipsOfTheRules()
    {
        struct Case {
            const char *rule;
            int population;   // of its ship, 0: none
        };
        for (const Case &c : {Case {"B3/S23", 5}, {"B36/S23", 5}, {"B368/S245", 5}, {"B36/S125", 6}, {"B3678/S34678", 13},
                 {"B2/S/3", 2}, {"B2/S345/4", 2}, {"B2/S2/25", 2}, {"B234/S2/5", 2}, {"B2/S/128", 2}, {"B13/S2/21", 1},
                 {"B2/S", 0}, {"B/S", 0}}) {
            Rule r;
            QVERIFY(Rule::parse(c.rule, r));
            const Pattern ship = shipOf(r);
            QVERIFY2(ship.population() == c.population, c.rule);
            int dx = 0, dy = 0;
            if (c.population > 1)
                QVERIFY2(travels(ship, r, &dx, &dy) && dx >= 0 && dy > 0, c.rule);   // heading down
        }
        Pattern block;
        QVERIFY(readRle("x = 2, y = 2\n2o$2o!", block));
        QVERIFY(!travels(block, Rule::conway()));
    }

    void methuselahsLive()
    {
        QCOMPARE(int(methuselahs().size()), 5);
        for (const Pattern &p : methuselahs()) {
            World w(160, 160);
            w.stamp(p, 78, 78);
            const int start = w.population();
            for (int i = 0; i < 100; ++i)
                w.step();
            QVERIFY2(w.population() > 0 && w.population() != start, p.name.c_str());
        }
    }
};

QTEST_GUILESS_MAIN(TestPatterns)
#include "tst_patterns.moc"
