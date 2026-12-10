#pragma once

#include "Pattern.h"

#include <cstdint>
#include <random>
#include <utility>
#include <vector>

namespace rinne {

// The idle corruption's world (PLAN.md 12.4): a screen's own grid over its windows, clear at first. Patterns land in
// it and live by Life's rules (B3/S23, no wrap), except that a cell that dies stays dead, black: each one leaves a black
// stain that only grows, its live cells at the edge, until no clear cell is left. Every change is kept, a tick at a
// time, so the whole of it can roll back, the last change first.
class Burn {
public:
    enum State : uint8_t { Clear = 0, Black = 1, Alive = 2 };

    Burn(int width, int height, uint64_t seed = 1);

    int width() const { return m_w; }
    int height() const { return m_h; }
    State at(int x, int y) const { return State(m_cells[size_t(y) * m_w + x]); }
    const std::vector<uint8_t> &cells() const { return m_cells; }
    int clearCount() const { return m_clear; }
    int ticks() const { return int(m_history.size()); }

    // The live cells of `p` with its top-left at (x, y) (cut by the edges).
    void land(const Pattern &p, int x, int y);
    // One of `patterns`, turned and flipped at random, where the most cells around are still clear (the best of a few
    // random tries). False when there is no room for it.
    bool landSomewhere(const std::vector<Pattern> &patterns);
    // One generation.
    void step();
    // The clear cells touching a black or live one turn black (one ring of the stains); with `all`, every cell, the live
    // ones too (the end: the screen is black).
    void erode(bool all = false);
    // What changed since the last tick becomes one tick of the history.
    void tick();
    // Undoes the last tick; false when there is none left (the grid is as it started).
    bool back();

private:
    void set(size_t i, State s);

    int m_w;
    int m_h;
    int m_clear;
    std::vector<uint8_t> m_cells;
    std::vector<uint8_t> m_count;   // scratch: live neighbours
    std::vector<std::pair<uint32_t, uint8_t>> m_pending;   // (cell, state before) since the last tick
    std::vector<std::vector<std::pair<uint32_t, uint8_t>>> m_history;
    std::mt19937_64 m_random;
};

} // namespace rinne
