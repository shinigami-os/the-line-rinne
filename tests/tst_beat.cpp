// The bass hits heard in what cava gives of known music (its real output for generated tracks, with The Line's settings),
// and the small soup each one drops.
#include "Beat.h"
#include "Runner.h"

#include <QtTest>
#include <vector>

using namespace rinne;

namespace {

// The mean of the lowest 10 bars of 64, in thousandths, 60 a second.
// kicks alone, 120 a minute
const std::vector<int> House = {
    3, 5, 28, 50, 79, 126, 208, 273, 337, 423, 431, 377, 320, 259, 170, 138, 102, 87, 74, 45, 38, 33, 24, 18, 15,
    12, 9, 8, 5, 4, 3, 13, 48, 78, 108, 144, 200, 322, 324, 408, 404, 368, 313, 198, 166, 117, 100, 85, 61, 43, 36,
    30, 25, 18, 14, 12, 10, 8, 6, 4, 3, 4, 24, 44, 72, 120, 137, 313, 368, 402, 401, 313, 255, 199, 137, 117, 85,
    72, 61, 43, 36, 31, 22, 19, 14, 12, 10, 8, 5, 4};
// kicks over a held bass: the second and the third 333 ms apart
const std::vector<int> HipHop = {
    333, 334, 334, 334, 338, 365, 358, 373, 400, 473, 512, 513, 479, 390, 354, 346, 354, 354, 343, 335, 330, 323,
    324, 326, 328, 328, 328, 327, 328, 328, 330, 330, 330, 330, 330, 330, 331, 331, 331, 332, 332, 332, 332, 333,
    333, 332, 332, 331, 334, 335, 337, 336, 336, 335, 336, 336, 337, 337, 338, 338, 339, 339, 339, 340, 342, 369,
    380, 387, 448, 486, 531, 525, 502, 412, 358, 365, 367, 365, 357, 343, 344, 335, 336, 337, 337, 340, 342, 336,
    365, 408, 502, 578, 571, 542, 473, 444, 366, 338, 319, 303, 306, 310, 313, 313, 312, 311, 311, 312, 313, 313,
    313, 313, 313, 313};
// 174 a minute, a bass that wavers
const std::vector<int> Fast = {
    343, 344, 347, 346, 348, 361, 368, 403, 443, 499, 503, 449, 390, 326, 222, 257, 258, 317, 356, 367, 371, 367,
    361, 348, 342, 342, 345, 347, 350, 350, 350, 348, 346, 346, 344, 342, 342, 341, 338, 337, 335, 332, 332, 329,
    326, 325, 323, 320, 319, 321, 322, 322, 323, 324, 325, 329, 334, 360, 388, 430, 471, 537, 554, 505, 445, 373,
    294, 286, 287, 301, 322, 330, 335, 338, 336, 328, 326, 325, 325, 325, 327, 329, 331, 335};
// a swell, no drum
const std::vector<int> Swell = {
    13, 14, 16, 18, 19, 21, 23, 24, 27, 28, 29, 32, 35, 37, 38, 41, 43, 46, 48, 50, 53, 57, 57, 60, 64, 67, 69, 71,
    75, 79, 81, 85, 90, 92, 97, 99, 102, 107, 112, 112, 117, 122, 125, 127, 130, 136, 141, 144, 146, 152, 155, 161,
    164, 166, 172, 175, 181, 184, 188, 194, 200, 200, 206, 212, 216, 219, 225, 229, 235, 241, 242, 248, 255, 258,
    262, 268, 272, 278, 282};
// a voice
const std::vector<int> Voice = {
    5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 14, 14, 22, 26, 30, 30, 29, 23, 15, 10, 6, 1, 0, 0, 0, 0, 0, 3, 6, 10, 18, 21,
    26, 26, 26, 21, 12, 12, 4, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 8, 12, 18, 20, 20, 18, 12, 9, 3};

// When hits are heard (ms), the low bars all at that level and the others loud and moving.
std::vector<int> hits(const std::vector<int> &levels)
{
    Beat beat;
    std::vector<int> out;
    for (size_t i = 0; i < levels.size(); ++i) {
        std::vector<double> bars(64, i % 7 / 7.0);
        std::fill_n(bars.begin(), 10, levels[i] / 1000.0);
        const int ms = int(i) * 1000 / 60;
        if (beat.hear(bars.data(), int(bars.size()), ms))
            out.push_back(ms);
    }
    return out;
}

} // namespace

class TestBeat : public QObject {
    Q_OBJECT

private slots:
    void hearsTheKicks()
    {
        QCOMPARE(hits(House), std::vector<int>({66, 550, 1066}));
        QCOMPARE(hits(HipHop), std::vector<int>({133, 1133, 1483}));
        QCOMPARE(hits(Fast), std::vector<int>({133, 966}));
    }

    void hearsNothingElse()
    {
        QVERIFY(hits(Swell).empty());
        QVERIFY(hits(Voice).empty());
        QVERIFY(hits(std::vector<int>(120, 0)).empty());
        QVERIFY(hits(std::vector<int>(120, 900)).empty());
    }

    // No bars (the visualiser is off), one, or a few: nothing read past them.
    void anyNumberOfBars()
    {
        Beat beat;
        const double bars[] = {0.1, 0.9, 0.9};
        QVERIFY(!beat.hear(nullptr, 0, 0));
        QVERIFY(beat.hear(bars, 1, 10));
        QVERIFY(!beat.hear(bars + 1, 2, 20));   // too soon after it
        QVERIFY(!beat.hear(nullptr, 0, 300));
        QVERIFY(beat.hear(bars + 1, 2, 310));
    }

    // The same from every side, small, and never the same twice.
    void aFlowerIsSymmetric()
    {
        for (uint64_t seed = 0; seed < 200; ++seed) {
            const Pattern p = flower(seed);
            QVERIFY(p.width == p.height && p.width >= 7 && p.width <= 12);
            for (int symmetry = 1; symmetry < 8; ++symmetry)
                QCOMPARE(p.transformed(symmetry).cells, p.cells);
        }
        QVERIFY(flower(1).cells != flower(2).cells);
    }
};

QTEST_APPLESS_MAIN(TestBeat)
#include "tst_beat.moc"
