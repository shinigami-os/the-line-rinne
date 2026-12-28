#include "World.h"

#include <algorithm>
#include <bit>
#include <cstdlib>
#include <cstring>

namespace rinne {

namespace {

uint64_t mix(uint64_t z)   // splitmix64's finaliser
{
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}

// What a tile adds to the world's hash: its own hash tied to its place, so equal tiles in two places don't cancel out.
uint64_t share(int t, uint64_t tileHash)
{
    return mix(tileHash ^ (uint64_t(t) * 0x9e3779b97f4a7c15ULL));
}

constexpr uint32_t CellBits = 24;
static_assert(MaxCells == int64_t(1) << CellBits);

uint32_t change(uint32_t cell, uint8_t before)
{
    return cell | uint32_t(before) << CellBits;
}

// The changes of a row of cells, the first one being `cell`, written to `to` (room for a whole row). Returns how many.
// No branch: in a busy tile it would be guessed wrong all the time.
size_t changesOf(const uint8_t *was, const uint8_t *is, int width, uint32_t cell, uint32_t *to)
{
    size_t n = 0;
    for (int x = 0; x < width; ++x) {
        to[n] = change(cell + uint32_t(x), was[x]);
        n += was[x] != is[x];
    }
    return n;
}

} // namespace

World::World(int width, int height)
    : m_w(std::clamp(width, 1, MaxSide))
    , m_h(std::clamp(height, 1, int(std::min<int64_t>(MaxSide, MaxCells / m_w))))
    , m_stride(m_w + 2)
    , m_tx((m_w + Tile - 1) / Tile)
    , m_ty((m_h + Tile - 1) / Tile)
    , m_cur(size_t(m_stride) * (m_h + 2), 0)
    , m_next(m_cur.size(), 0)
    , m_display(size_t(m_w) * m_h, 0)
    , m_changed(size_t(m_tx) * m_ty, 1)
    , m_nowChanged(m_changed.size(), 0)
    , m_fade(m_changed.size(), 0)
    , m_tileVersion(m_changed.size(), m_version)
    , m_visible(m_changed.size(), 1)
    , m_tileHash(m_changed.size(), 0)
    , m_hashStale(m_changed.size(), 1)
{
    for (size_t t = 0; t < m_tileHash.size(); ++t)
        m_hashSum += share(int(t), 0);
    m_visibleSum = m_hashSum;
    retune();
}

void World::retune()
{
    for (int c = 0; c < 2; ++c)
        for (int n = 0; n <= 8; ++n)
            m_next18[c * 9 + n] = ((c ? m_rule.survive : m_rule.birth) >> n) & 1;
    for (int d = 0; d < 256; ++d)
        m_decay[d] = d >= 1 && d < fade() ? uint8_t(d + 1) : 0;
    // bytes past the new last one must still go: every tile looks at its own again
    std::fill(m_fade.begin(), m_fade.end(), uint8_t(fade() + 1));
}

void World::setRule(const Rule &rule)
{
    if (rule == m_rule)
        return;
    leaveFuture();
    m_rule = rule;
    retune();
    if (stages())   // a stage the rule does not have is an empty cell
        for (uint8_t &byte : m_display)
            if (byte < Born && byte > fade())
                byte = 0;
    std::fill(m_changed.begin(), m_changed.end(), 1);
    std::fill(m_hashStale.begin(), m_hashStale.end(), 1);   // what is hashed depends on it
}

void World::setTrail(int generations)
{
    m_trail = std::clamp(generations, 0, TrailMax);
    retune();
}

int World::population() const
{
    int n = 0;
    for (int y = 0; y < m_h; ++y) {
        const uint8_t *row = m_cur.data() + index(0, y);
        for (int x = 0; x < m_w; ++x)
            n += row[x];
    }
    return n;
}

// ------------------------------------------------------------------ edits

void World::touch(int t)
{
    m_changed[t] = 1;
    m_fade[t] = uint8_t(fade() + 1);
    m_hashStale[t] = 1;
    m_tileVersion[t] = ++m_version;
}

void World::show(uint32_t cell, uint8_t byte)
{
    leaveFuture();
    if (!m_past.empty()) {
        m_past.back().push_back(change(cell, m_display[cell]));
        ++m_pastChanges;
    }
    write(cell, byte);
}

void World::write(uint32_t cell, uint8_t byte)
{
    const int x = int(cell % uint32_t(m_w)), y = int(cell / uint32_t(m_w));
    m_cur[index(x, y)] = byte >= Born;
    m_display[cell] = byte >= Born || byte <= fade() ? byte : 0;
    touch(tileOf(x, y));
}

void World::put(int x, int y, uint8_t byte, bool kept)
{
    const uint32_t cell = uint32_t(y) * uint32_t(m_w) + uint32_t(x);
    const uint8_t before = m_display[cell];
    if (state(before) == byte)
        return;
    if (kept && m_editDepth > 0)
        m_edit.push_back(change(cell, before));
    show(cell, byte);
}

void World::beginEdit()
{
    ++m_editDepth;
}

void World::endEdit()
{
    if (m_editDepth == 0 || --m_editDepth > 0 || m_edit.empty())
        return;
    for (const Edit &e : m_redo)
        m_historyCells -= e.changes.size();
    m_redo.clear();
    m_historyCells += m_edit.size();
    m_undo.push_back({std::move(m_edit), m_generation});
    m_edit.clear();
    while (m_undo.size() > 1 && (m_undo.size() > UndoSteps || m_historyCells > UndoCells)) {
        m_historyCells -= m_undo.front().changes.size();
        m_undo.pop_front();
    }
}

void World::set(int x, int y, bool on)
{
    beginEdit();
    put(wrapX(x), wrapY(y), on ? Alive : 0);
    endEdit();
}

void World::stroke(int x0, int y0, int x1, int y1, bool on)
{
    beginEdit();
    const int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0);
    const int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        put(wrapX(x0), wrapY(y0), on ? Alive : 0);
        if (x0 == x1 && y0 == y1)
            break;
        const int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
    endEdit();
}

void World::stamp(const Pattern &p, int x, int y, Stamp mode)
{
    beginEdit();
    for (int py = 0; py < p.height; ++py) {
        for (int px = 0; px < p.width; ++px) {
            const int s = p.at(px, py);   // 0 empty, 1 alive, 2 .. dying
            const uint8_t byte = s == 1 ? Alive : s > 1 && s < m_rule.states ? uint8_t(s - 1) : uint8_t(0);
            if (byte || mode == Stamp::Overwrite)
                put(wrapX(x + px), wrapY(y + py), byte, mode != Stamp::Drop);
        }
    }
    endEdit();
}

void World::clear()
{
    beginEdit();
    for (int y = 0; y < m_h; ++y)
        for (int x = 0; x < m_w; ++x)
            put(x, y, 0);
    endEdit();
}

void World::soup(double density, uint64_t seed)
{
    soup(density, seed, 0, 0, m_w, m_h);
}

void World::soup(double density, uint64_t seed, int x, int y, int w, int h)
{
    uint64_t s = seed;
    beginEdit();
    for (int dy = 0; dy < std::min(h, m_h); ++dy) {
        for (int dx = 0; dx < std::min(w, m_w); ++dx) {
            const uint64_t r = mix(s += 0x9e3779b97f4a7c15ULL);
            put(wrapX(x + dx), wrapY(y + dy), double(r >> 11) * 0x1.0p-53 < density ? Alive : 0);
        }
    }
    endEdit();
}

// Each change's byte swapped with the cell's: `back` undoes them (the last one first), then without it they are made
// again.
template <typename Write>
void World::swap(std::vector<uint32_t> &changes, bool back, Write write)
{
    for (size_t n = changes.size(), i = 0; i < n; ++i) {
        uint32_t &c = changes[back ? n - 1 - i : i];
        const uint32_t cell = c & ((1u << CellBits) - 1);
        const uint8_t byte = uint8_t(c >> CellBits);
        c = change(cell, m_display[cell]);
        write(cell, byte);
    }
}

bool World::undo()
{
    if (std::none_of(m_undo.begin(), m_undo.end(), [this](const Edit &e) { return e.generation <= m_generation; }))
        return false;
    leaveFuture();
    Edit e = std::move(m_undo.back());
    m_undo.pop_back();
    swap(e.changes, true, [this](uint32_t cell, uint8_t byte) { show(cell, byte); });
    m_redo.push_back(std::move(e));
    return true;
}

bool World::redo()
{
    if (m_redo.empty() || !m_future.empty())
        return false;
    Edit e = std::move(m_redo.back());
    m_redo.pop_back();
    swap(e.changes, false, [this](uint32_t cell, uint8_t byte) { show(cell, byte); });
    e.generation = m_generation;
    m_undo.push_back(std::move(e));
    return true;
}

void World::forgetHistory()
{
    m_undo.clear();
    m_redo.clear();
    m_edit.clear();
    m_historyCells = 0;
    m_past.clear();
    m_future.clear();
    m_pastChanges = 0;
}

// ------------------------------------------------------------------ the past

void World::setPast(size_t changes, int generations)
{
    m_pastLimit = changes;
    m_pastMost = std::max(0, generations);
    if (m_pastMost == 0) {
        leaveFuture();
        m_past.clear();
        m_pastChanges = 0;
    }
}

bool World::back()
{
    if (m_past.empty() || m_editDepth > 0)
        return false;
    std::vector<uint32_t> last = std::move(m_past.back());
    m_past.pop_back();
    m_pastChanges -= last.size();
    swap(last, true, [this](uint32_t cell, uint8_t byte) { write(cell, byte); });
    m_future.push_back(std::move(last));
    --m_generation;
    return true;
}

void World::forward()
{
    std::vector<uint32_t> next = std::move(m_future.back());
    m_future.pop_back();
    swap(next, false, [this](uint32_t cell, uint8_t byte) { write(cell, byte); });
    m_pastChanges += next.size();
    m_past.push_back(std::move(next));
    ++m_generation;
}

// Something else happens at a generation gone back to: what came after it is lost, the edits made there with it.
void World::leaveFuture()
{
    if (m_future.empty())
        return;
    m_future.clear();
    for (const Edit &e : m_redo)
        m_historyCells -= e.changes.size();
    m_redo.clear();
    while (!m_undo.empty() && m_undo.back().generation > m_generation) {
        m_historyCells -= m_undo.back().changes.size();
        m_undo.pop_back();
    }
}

void World::copyFrom(const World &other, int dx, int dy)
{
    std::fill(m_cur.begin(), m_cur.end(), 0);
    std::fill(m_display.begin(), m_display.end(), 0);
    for (int y = 0; y < other.m_h; ++y) {
        const int ny = y + dy;
        if (ny < 0 || ny >= m_h)
            continue;
        for (int x = 0; x < other.m_w; ++x) {
            const int nx = x + dx;
            const uint8_t byte = other.state(other.m_display[size_t(y) * other.m_w + x]);
            if (nx < 0 || nx >= m_w || byte == 0 || (byte < Born && (!stages() || byte > fade())))
                continue;
            m_cur[index(nx, ny)] = byte >= Born;
            m_display[size_t(ny) * m_w + nx] = byte;
        }
    }
    for (size_t t = 0; t < m_changed.size(); ++t)
        touch(int(t));
    m_generation = other.m_generation;
    forgetHistory();
}

Pattern World::toPattern() const
{
    Pattern p;
    p.width = m_w;
    p.height = m_h;
    p.rule = m_rule.text();
    p.cells.resize(size_t(m_w) * m_h);
    for (size_t i = 0; i < p.cells.size(); ++i) {
        const uint8_t byte = state(m_display[i]);
        p.cells[i] = byte >= Born ? 1 : byte ? uint8_t(byte + 1) : uint8_t(0);
    }
    return p;
}

// ------------------------------------------------------------------ hashes

uint64_t World::tileHash(int t) const
{
    const int tx = t % m_tx, ty = t / m_tx;
    const int x0 = tx * Tile, x1 = std::min(x0 + Tile, m_w);
    const int y0 = ty * Tile, y1 = std::min(y0 + Tile, m_h);
    uint64_t h = 0x243f6a8885a308d3ULL;
    uint8_t stage[Tile];
    for (int y = y0; y < y1; ++y) {
        const uint8_t *row = m_cur.data() + index(x0, y);
        if (stages()) {   // the dying cells count too; born or alive is the same state
            const uint8_t *shown = m_display.data() + size_t(y) * m_w + x0;
            for (int i = 0; i < x1 - x0; ++i)
                stage[i] = std::min(shown[i], Born);
            row = stage;
        }
        for (int i = 0; i < x1 - x0; i += 8) {
            uint64_t v = 0;
            std::memcpy(&v, row + i, size_t(std::min(8, x1 - x0 - i)));
            h = std::rotl(h ^ v, 29) * 0x9e3779b97f4a7c15ULL;
        }
    }
    return mix(h);
}

void World::refreshHashes()
{
    for (size_t t = 0; t < m_hashStale.size(); ++t) {
        if (!m_hashStale[t])
            continue;
        const uint64_t before = share(int(t), m_tileHash[t]);
        m_tileHash[t] = tileHash(int(t));
        const uint64_t now = share(int(t), m_tileHash[t]);
        m_hashSum += now - before;
        if (m_visible[t])
            m_visibleSum += now - before;
        m_hashStale[t] = 0;
    }
}

void World::setVisibleTiles(const std::vector<uint8_t> &visible)
{
    refreshHashes();
    m_visible.assign(m_tileHash.size(), 1);
    std::copy_n(visible.begin(), std::min(visible.size(), m_visible.size()), m_visible.begin());
    m_visibleSum = 0;
    for (size_t t = 0; t < m_tileHash.size(); ++t)
        if (m_visible[t])
            m_visibleSum += share(int(t), m_tileHash[t]);
}

uint64_t World::hash()
{
    refreshHashes();
    return m_hashSum;
}

uint64_t World::visibleHash()
{
    refreshHashes();
    return m_visibleSum;
}

// ------------------------------------------------------------------ a step

// The halo: the last row above the first, the first row below the last, the same for the columns (corners included,
// as the rows are copied first), so a step reads its neighbours without wrapping a coordinate.
void World::fillHalo()
{
    uint8_t *c = m_cur.data();
    const int S = m_stride;
    std::copy_n(c + size_t(m_h) * S + 1, m_w, c + 1);
    std::copy_n(c + size_t(S) + 1, m_w, c + size_t(m_h + 1) * S + 1);
    for (int y = 0; y < m_h + 2; ++y) {
        uint8_t *row = c + size_t(y) * S;
        row[0] = row[m_w];
        row[m_w + 1] = row[1];
    }
}

template <bool Stages>
int World::stepTile(int tx, int ty)
{
    const int x0 = tx * Tile, x1 = std::min(x0 + Tile, m_w);
    const int y0 = ty * Tile, y1 = std::min(y0 + Tile, m_h);
    const int n = x1 - x0;
    const uint8_t first = fade() > 0 ? 1 : 0;
    uint8_t changed = 0, dirty = 0;
    uint8_t count[Tile];
    for (int y = y0; y < y1; ++y) {
        // up[x], mid[x], dn[x]: cell x of rows y - 1, y, y + 1 (x = -1 and x = width are the halo)
        const uint8_t *up = m_cur.data() + size_t(y) * m_stride + 1 + x0;
        const uint8_t *mid = up + m_stride;
        const uint8_t *dn = mid + m_stride;
        uint8_t *out = m_next.data() + size_t(y + 1) * m_stride + 1 + x0;
        uint8_t *disp = m_display.data() + size_t(y) * m_w + x0;
        for (int i = 0; i < n; ++i)
            count[i] = uint8_t(up[i - 1] + up[i] + up[i + 1] + mid[i - 1] + mid[i + 1] + dn[i - 1] + dn[i] + dn[i + 1]);
        for (int i = 0; i < n; ++i) {
            const uint8_t c = mid[i];
            const uint8_t d = disp[i];
            uint8_t s = m_next18[c * 9 + count[i]];
            if constexpr (Stages)
                s &= uint8_t(c | (d == 0));   // nothing is born in a dying cell
            out[i] = s;
            changed |= s ^ c;
            const uint8_t nd = s ? uint8_t(Born + c) : (c ? first : m_decay[d]);
            disp[i] = nd;
            dirty |= nd ^ d;
        }
    }
    return (changed ? 1 : 0) | (dirty ? 2 : 0);
}

int World::fadeTile(int tx, int ty)
{
    const int x0 = tx * Tile, x1 = std::min(x0 + Tile, m_w);
    const int y0 = ty * Tile, y1 = std::min(y0 + Tile, m_h);
    uint8_t dirty = 0;
    for (int y = y0; y < y1; ++y) {
        const uint8_t *cells = m_cur.data() + index(x0, y);
        uint8_t *disp = m_display.data() + size_t(y) * m_w + x0;
        for (int i = 0; i < x1 - x0; ++i) {
            const uint8_t d = disp[i];
            const uint8_t nd = cells[i] ? Alive : m_decay[d];
            disp[i] = nd;
            dirty |= nd ^ d;
        }
    }
    return dirty ? 2 : 0;
}

// A tile that is not stepped keeps last generation's cells in the other buffer too: it was not stepped because neither
// it nor a tile around it changed (an edit counts as a change), so both buffers already hold the same cells there.
// Dying stages are stepped, not only faded: a cell that ends its last one can be born again.
void World::step()
{
    if (!m_future.empty()) {
        forward();
        return;
    }
    const bool keep = m_pastMost > 0;
    uint8_t before[Tile * Tile];
    size_t noted = 0;
    fillHalo();
    const uint64_t version = ++m_version;
    std::fill(m_nowChanged.begin(), m_nowChanged.end(), 0);
    for (int ty = 0; ty < m_ty; ++ty) {
        for (int tx = 0; tx < m_tx; ++tx) {
            const int t = ty * m_tx + tx;
            bool active = !m_tilesOn;
            for (int dy = -1; dy <= 1 && !active; ++dy) {
                const int ny = (ty + dy + m_ty) % m_ty;
                for (int dx = -1; dx <= 1 && !active; ++dx)
                    active = m_changed[ny * m_tx + (tx + dx + m_tx) % m_tx];
            }
            const int x0 = tx * Tile, w = std::min(int(Tile), m_w - x0), y0 = ty * Tile, h = std::min(int(Tile), m_h - y0);
            const uint8_t *shown = m_display.data() + size_t(y0) * m_w + x0;
            if (keep && (active || m_fade[t]))
                for (int y = 0; y < h; ++y)
                    std::memcpy(before + y * Tile, shown + size_t(y) * m_w, size_t(w));
            const int r = stages() ? (active || m_fade[t] ? stepTile<true>(tx, ty) : 0)
                : active ? stepTile<false>(tx, ty) : m_fade[t] ? fadeTile(tx, ty) : 0;
            if (keep && (r & 2)) {
                if (m_noted.size() < noted + Tile * Tile)
                    m_noted.resize(noted + Tile * Tile);
                for (int y = 0; y < h; ++y)
                    noted += changesOf(before + y * Tile, shown + size_t(y) * m_w, w,
                        uint32_t(y0 + y) * uint32_t(m_w) + uint32_t(x0), m_noted.data() + noted);
            }
            if (r & 1) {
                m_nowChanged[t] = 1;
                m_hashStale[t] = 1;
                m_fade[t] = uint8_t(fade() + 1);
            } else if (m_fade[t]) {
                --m_fade[t];
            }
            if (r & 2) {
                m_tileVersion[t] = version;
                if (stages())
                    m_hashStale[t] = 1;
            }
        }
    }
    std::swap(m_cur, m_next);
    std::swap(m_changed, m_nowChanged);
    ++m_generation;
    if (!keep)
        return;
    m_past.emplace_back(m_noted.begin(), m_noted.begin() + ptrdiff_t(noted));   // (exactly as big as it needs to be)
    m_pastChanges += noted;
    while (int(m_past.size()) > m_pastMost || (m_pastChanges > m_pastLimit && m_past.size() > 1)) {
        m_pastChanges -= m_past.front().size();
        m_past.pop_front();
    }
}

} // namespace rinne
