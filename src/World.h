#pragma once

#include "Pattern.h"

#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace rinne {

// A life-like rule as the neighbour counts that give a birth (B) and that let a live cell stay (S): "B3/S23" is Conway's.
struct Rule {
    uint16_t birth = 0;     // bit n set: a dead cell with n live neighbours is born
    uint16_t survive = 0;   // bit n set: a live cell with n live neighbours stays alive

    static Rule conway() { return {1u << 3, (1u << 2) | (1u << 3)}; }
    // "B3/S23", "b36/s23", "B2/S", "B3S23": false (and `out` untouched) for anything else.
    static bool parse(const std::string &text, Rule &out);
    std::string text() const;
    bool operator==(const Rule &) const = default;
};

// One world's cells on a torus (both axes wrap), stepped generation by generation, and the byte per cell the shader
// draws from (`display`):
//   0            empty
//   1 .. trail   dead for that many generations: the trail, fading
//   Born         born this generation
//   Alive        alive for longer (not counted further, so a still life stops changing after one generation)
// Work is done in tiles of Tile x Tile cells: a tile is stepped only when it or a tile around it changed in the last
// generation, so a settled part of the world costs nothing.
class World {
public:
    static constexpr int Tile = 32;
    static constexpr uint8_t Born = 128;
    static constexpr uint8_t Alive = 129;
    static constexpr int TrailMax = 15;
    static constexpr int UndoSteps = 64;
    static constexpr size_t UndoCells = size_t(1) << 20;   // cells kept for undo, all steps together

    World(int width, int height);

    int width() const { return m_w; }
    int height() const { return m_h; }
    uint64_t generation() const { return m_generation; }
    void setGeneration(uint64_t generation) { m_generation = generation; }

    void setRule(const Rule &rule);
    const Rule &rule() const { return m_rule; }
    void setTrail(int generations);   // 0 (none) .. TrailMax
    int trail() const { return m_trail; }
    // Off: every tile is stepped every generation (the tests compare both ways, the bench measures both).
    void setTiles(bool on) { m_tilesOn = on; }

    // Cells. Any x and y: they wrap.
    bool alive(int x, int y) const { return m_cur[index(wrapX(x), wrapY(y))]; }
    int population() const;
    void step();

    // Edits. The cells changed between beginEdit() and endEdit() are one step of the history; an edit made outside a
    // group is a step of its own. Groups may nest: the outermost one counts.
    void beginEdit();
    void endEdit();
    void set(int x, int y, bool on);
    void stroke(int x0, int y0, int x1, int y1, bool on);   // every cell on the segment, no gap even when it is long
    // The pattern's top-left at (x, y). Overwrite clears the rest of its rectangle; Add only adds its live cells.
    enum class Stamp { Overwrite, Add };
    void stamp(const Pattern &p, int x, int y, Stamp mode = Stamp::Overwrite);
    void clear();
    void soup(double density, uint64_t seed);
    void soup(double density, uint64_t seed, int x, int y, int w, int h);
    bool undo();
    bool redo();
    bool canUndo() const { return !m_undo.empty(); }
    bool canRedo() const { return !m_redo.empty(); }

    // Another world's cells, its (x, y) landing on (x + dx, y + dy) here when that is inside this world (no wrap):
    // what a layout change keeps. Not an edit (no history), and the history is forgotten.
    void copyFrom(const World &other, int dx, int dy);
    Pattern toPattern() const;

    // What changed, for the views: every step and every edit gives a new version, and each tile keeps the version of
    // its last display change. A view uploads the tiles newer than what it last uploaded.
    const uint8_t *display() const { return m_display.data(); }   // width * height bytes, row after row
    int tilesX() const { return m_tx; }
    int tilesY() const { return m_ty; }
    uint64_t version() const { return m_version; }
    uint64_t tileVersion(int tx, int ty) const { return m_tileVersion[size_t(ty) * m_tx + tx]; }
    const std::vector<uint64_t> &tileVersions() const { return m_tileVersion; }

    // A hash of every cell, and one of the tiles some screen shows (1 per tile in `visible`, all of them by default):
    // what tells that the world, or what is seen of it, repeats.
    void setVisibleTiles(const std::vector<uint8_t> &visible);
    uint64_t hash();
    uint64_t visibleHash();

private:
    int wrapX(int x) const { x %= m_w; return x < 0 ? x + m_w : x; }
    int wrapY(int y) const { y %= m_h; return y < 0 ? y + m_h : y; }
    // cell (x, y) in the buffers with their one-cell halo
    int index(int x, int y) const { return (y + 1) * m_stride + x + 1; }
    int tileOf(int x, int y) const { return (y / Tile) * m_tx + x / Tile; }
    void buildTables();
    void fillHalo();
    void put(int x, int y, bool on);   // x and y inside; records the change in the open edit
    void touch(int t);
    void forgetHistory();
    void flip(const std::vector<uint32_t> &cells);
    // One tile: the next state and the display bytes (step), or the display bytes alone (fade). Return what changed:
    // bit 0 the state, bit 1 the display.
    int stepTile(int tx, int ty);
    int fadeTile(int tx, int ty);
    uint64_t tileHash(int t) const;
    void refreshHashes();

    int m_w;
    int m_h;
    int m_stride;
    int m_tx;
    int m_ty;
    uint64_t m_generation = 0;
    uint64_t m_version = 1;
    Rule m_rule = Rule::conway();
    int m_trail = 4;
    bool m_tilesOn = true;

    std::vector<uint8_t> m_cur;       // 0 / 1, with the halo
    std::vector<uint8_t> m_next;
    std::vector<uint8_t> m_display;   // no halo

    std::vector<uint8_t> m_changed;   // per tile: its state changed in the last step, or an edit touched it since
    std::vector<uint8_t> m_nowChanged;
    std::vector<uint8_t> m_fade;      // per tile: generations its display bytes still change by themselves
    std::vector<uint64_t> m_tileVersion;

    std::vector<uint8_t> m_visible;
    std::vector<uint64_t> m_tileHash;
    std::vector<uint8_t> m_hashStale;
    uint64_t m_hashSum = 0;
    uint64_t m_visibleSum = 0;

    int m_editDepth = 0;
    std::vector<uint32_t> m_edit;                 // cells flipped by the open edit (y * width + x)
    std::deque<std::vector<uint32_t>> m_undo;
    std::deque<std::vector<uint32_t>> m_redo;
    size_t m_historyCells = 0;

    uint8_t m_next18[18];             // next state from (alive * 9 + live neighbours)
    uint8_t m_decay[256];             // a dead cell's display byte, one generation later
};

} // namespace rinne
