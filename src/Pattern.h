#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace rinne {

// A rectangle of cells (0 empty, 1 alive, 2 and more the dying stages of a rule that has some, see Rule), with its name
// and the notes of the file it came from.
struct Pattern {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> cells;           // width * height, row after row
    std::string name;
    std::string rule;                     // as the file states it ("B3/S23"), "" when it does not
    std::vector<std::string> comments;    // RLE #C and #O lines, plaintext ! lines

    uint8_t at(int x, int y) const { return cells[size_t(y) * width + x]; }
    int population() const;   // the live cells
    // The 8 symmetries of the square: 0..3 turn it a quarter clockwise that many times, 4..7 mirror it left to right
    // first, then turn it the same way.
    Pattern transformed(int symmetry) const;
    // Cut down to the bounding box of the cells that are not empty (0 x 0 when there are none).
    Pattern trimmed() const;
    bool sameCells(const Pattern &other) const;

    // A horizontal line of live cells, one cell thick.
    static Pattern line(int length);
};

// Whatever a file claims, a pattern larger than this is refused.
constexpr int MaxSide = 16384;
constexpr int64_t MaxCells = int64_t(16) * 1024 * 1024;

// The readers return false, and leave `out` alone, on anything they do not understand. An RLE's dying cells (Golly's
// letters: B, C ... X, pA ...) are read when its rule has as many states.
bool readRle(const std::string &text, Pattern &out);        // Golly / LifeWiki RLE (.rle)
bool readPlaintext(const std::string &text, Pattern &out);  // LifeWiki plaintext (.cells)
bool readPattern(const std::string &text, Pattern &out);    // either, told apart by the first meaningful line
std::string writeRle(const Pattern &p);

// Small patterns that live for a long time and leave debris behind (R-pentomino, acorn, B- and pi-heptomino, rabbits):
// what Add life drops into a world that settled. Classics, written here by hand.
const std::vector<Pattern> &methuselahs();

} // namespace rinne
