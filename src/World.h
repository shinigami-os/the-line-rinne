#pragma once

#include "Pattern.h"
#include "Rule.h"

#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace rinne {

// One world's cells on a torus (both axes wrap), stepped generation by generation, and the byte per cell the shader
// draws from (`display`):
//   0            empty
//   1 .. fade    dead for that many generations, fading: with a rule of 2 states the trail, which is only seen; with more,
//                the rule's dying stages, which are part of the world's state
//   Born         born this generation
//   Alive        alive for longer (not counted further, so a still life stops changing after one generation)
// Work is done in tiles of Tile x Tile cells: a tile is stepped only when it or a tile around it changed in the last
// generation (or has dying cells), so a settled part of the world costs nothing.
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
    void setTrail(int generations);   // 0 (none) .. TrailMax; a rule with dying stages shows those instead
    int trail() const { return m_trail; }
    int fade() const { return m_rule.states > 2 ? m_rule.states - 2 : m_trail; }   // the last byte of a dead cell
    // Off: every tile is stepped every generation (the tests compare both ways, the bench measures both).
    void setTiles(bool on) { m_tilesOn = on; }

    // Cells. Any x and y: they wrap.
    bool alive(int x, int y) const { return m_cur[index(wrapX(x), wrapY(y))]; }
    int population() const;
    void step();

    // The past: the last generations, edits included, kept to go back over: at most `changes` cells changed (4 bytes each)
    // and `generations`. 0 (as made) keeps none. Having gone back, step() goes forward over the same generations and
    // edits again, until an edit or another rule makes a new way from there.
    void setPast(size_t changes, int generations);
    int past() const { return int(m_past.size()); }   // how many generations it can go back
    bool back();   // false when it can't, or in the middle of an edit

    // Edits. The cells changed between beginEdit() and endEdit() are one step of the history; an edit made outside a
    // group is a step of its own. Groups may nest: the outermost one counts.
    void beginEdit();
    void endEdit();
    // (a cell set dead is empty at once: no dying stage)
    void set(int x, int y, bool on);
    void stroke(int x0, int y0, int x1, int y1, bool on);   // every cell on the segment, no gap even when it is long
    // The pattern's top-left at (x, y). Overwrite clears the rest of its rectangle; Add only adds its cells that are not
    // empty; Drop does as Add but stays out of the history: undo goes over what somebody made. Its dying cells are empty
    // ones where the rule has no such stage.
    enum class Stamp { Overwrite, Add, Drop };
    void stamp(const Pattern &p, int x, int y, Stamp mode = Stamp::Overwrite);
    void clear();
    void soup(double density, uint64_t seed);
    void soup(double density, uint64_t seed, int x, int y, int w, int h);
    // The last edit still there at this generation (gone back, the later ones are not), and the last one undone (having
    // gone back, step() is what makes them again).
    bool undo();
    bool redo();

    // Another world's cells, its (x, y) landing on (x + dx, y + dy) here when that is inside this world (no wrap):
    // what a layout change keeps. Dying cells come along when both rules have their stage. Not an edit (no history), and
    // the history is forgotten.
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
    bool stages() const { return m_rule.states > 2; }
    // A display byte as the state it stands for: Alive, a dying stage, or 0 (a trail is no state).
    uint8_t state(uint8_t byte) const { return byte >= Born ? Alive : stages() ? byte : uint8_t(0); }
    void retune();   // the rule or the trail changed
    void fillHalo();
    // x and y inside, a state; the open edit has the change, when it is `kept`
    void put(int x, int y, uint8_t byte, bool kept = true);
    void show(uint32_t cell, uint8_t byte);    // an edited cell: the past has it too
    void write(uint32_t cell, uint8_t byte);
    void touch(int t);
    void forgetHistory();
    void leaveFuture();
    void forward();
    template <typename Write> void swap(std::vector<uint32_t> &changes, bool back, Write write);
    // One tile: the next state and the display bytes (step), or the display bytes alone (fade). Return what changed:
    // bit 0 the live cells, bit 1 the display.
    template <bool Stages> int stepTile(int tx, int ty);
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

    std::vector<uint8_t> m_cur;       // 1 alive, 0 not, with the halo
    std::vector<uint8_t> m_next;
    std::vector<uint8_t> m_display;   // no halo

    std::vector<uint8_t> m_changed;   // per tile: its live cells changed in the last step, or an edit touched it since
    std::vector<uint8_t> m_nowChanged;
    std::vector<uint8_t> m_fade;      // per tile: generations its display bytes still change by themselves
    std::vector<uint64_t> m_tileVersion;

    std::vector<uint8_t> m_visible;
    std::vector<uint64_t> m_tileHash;
    std::vector<uint8_t> m_hashStale;
    uint64_t m_hashSum = 0;
    uint64_t m_visibleSum = 0;

    // A change, in one word: the cell (y * width + x, under 2^24: MaxCells) and, above it, the byte it had before.
    struct Edit {
        std::vector<uint32_t> changes;   // in order
        uint64_t generation = 0;         // when it was made
    };
    int m_editDepth = 0;
    std::vector<uint32_t> m_edit;        // the open edit's changes
    std::deque<Edit> m_undo;
    std::deque<Edit> m_redo;
    size_t m_historyCells = 0;

    // Each generation's changes and those of the edits made after it, and the same for those gone back over, the next
    // one last.
    std::deque<std::vector<uint32_t>> m_past;
    std::vector<std::vector<uint32_t>> m_future;
    size_t m_pastChanges = 0;            // of m_past
    size_t m_pastLimit = 0;
    int m_pastMost = 0;
    std::vector<uint32_t> m_noted;       // scratch: the changes of the generation being made

    uint8_t m_next18[18];             // next state from (alive * 9 + live neighbours)
    uint8_t m_decay[256];             // a dead cell's byte, one generation later
};

} // namespace rinne
