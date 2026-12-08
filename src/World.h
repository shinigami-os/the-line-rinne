#pragma once

#include <cstdint>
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

    World(int width, int height);

    int width() const { return m_w; }
    int height() const { return m_h; }
    uint64_t generation() const { return m_generation; }

    void setRule(const Rule &rule);
    const Rule &rule() const { return m_rule; }
    void setTrail(int generations);   // 0 (none) .. TrailMax
    int trail() const { return m_trail; }
    // Off: every tile is stepped every generation (the tests compare both ways, the bench measures both).
    void setTiles(bool on) { m_tilesOn = on; }

    // Any x and y: they wrap.
    bool alive(int x, int y) const { return m_cur[index(wrapX(x), wrapY(y))]; }
    void set(int x, int y, bool on);
    void clear();
    void soup(double density, uint64_t seed);
    int population() const;

    void step();

    // width * height bytes, row after row.
    const uint8_t *display() const { return m_display.data(); }
    int tilesX() const { return m_tx; }
    int tilesY() const { return m_ty; }
    // The tiles whose display bytes changed since the last clearDirty(): what a view uploads.
    bool tileDirty(int tx, int ty) const { return m_dirty[ty * m_tx + tx]; }
    void clearDirty();

private:
    int wrapX(int x) const { x %= m_w; return x < 0 ? x + m_w : x; }
    int wrapY(int y) const { y %= m_h; return y < 0 ? y + m_h : y; }
    // cell (x, y) in the buffers with their one-cell halo
    int index(int x, int y) const { return (y + 1) * m_stride + x + 1; }
    void buildTables();
    void fillHalo();
    void touch(int x, int y);
    // One tile: the next state and the display bytes (step), or the display bytes alone (fade). Return what changed:
    // bit 0 the state, bit 1 the display.
    int stepTile(int tx, int ty);
    int fadeTile(int tx, int ty);

    int m_w;
    int m_h;
    int m_stride;
    int m_tx;
    int m_ty;
    uint64_t m_generation = 0;
    Rule m_rule = Rule::conway();
    int m_trail = 4;
    bool m_tilesOn = true;

    std::vector<uint8_t> m_cur;       // 0 / 1, with the halo
    std::vector<uint8_t> m_next;
    std::vector<uint8_t> m_display;   // no halo

    std::vector<uint8_t> m_changed;   // per tile: its state changed in the last step, or an edit touched it since
    std::vector<uint8_t> m_fade;      // per tile: generations its display bytes still change by themselves
    std::vector<uint8_t> m_dirty;     // per tile: display changed since clearDirty()
    std::vector<uint8_t> m_nowChanged;

    uint8_t m_next18[18];             // next state from (alive * 9 + live neighbours)
    uint8_t m_decay[256];             // a dead cell's display byte, one generation later
};

} // namespace rinne
