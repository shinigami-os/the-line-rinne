#include "World.h"

#include <algorithm>
#include <bit>
#include <cctype>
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

} // namespace

bool Rule::parse(const std::string &text, Rule &out)
{
    Rule r;
    size_t i = 0;
    auto digits = [&](uint16_t &mask) {
        while (i < text.size() && text[i] >= '0' && text[i] <= '8')
            mask |= uint16_t(1u << (text[i++] - '0'));
    };
    if (i >= text.size() || std::tolower(static_cast<unsigned char>(text[i])) != 'b')
        return false;
    ++i;
    digits(r.birth);
    if (i < text.size() && text[i] == '/')
        ++i;
    if (i >= text.size() || std::tolower(static_cast<unsigned char>(text[i])) != 's')
        return false;
    ++i;
    digits(r.survive);
    if (i != text.size())
        return false;
    out = r;
    return true;
}

std::string Rule::text() const
{
    std::string s = "B";
    for (int n = 0; n <= 8; ++n)
        if (birth & (1u << n))
            s += char('0' + n);
    s += "/S";
    for (int n = 0; n <= 8; ++n)
        if (survive & (1u << n))
            s += char('0' + n);
    return s;
}

World::World(int width, int height)
    : m_w(std::clamp(width, 1, MaxSide))
    , m_h(std::clamp(height, 1, MaxSide))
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
    buildTables();
}

void World::buildTables()
{
    for (int c = 0; c < 2; ++c)
        for (int n = 0; n <= 8; ++n)
            m_next18[c * 9 + n] = ((c ? m_rule.survive : m_rule.birth) >> n) & 1;
    for (int d = 0; d < 256; ++d)
        m_decay[d] = d >= 1 && d < Born && d < m_trail ? uint8_t(d + 1) : 0;
}

void World::setRule(const Rule &rule)
{
    m_rule = rule;
    buildTables();
    std::fill(m_changed.begin(), m_changed.end(), 1);
}

void World::setTrail(int generations)
{
    m_trail = std::clamp(generations, 0, TrailMax);
    buildTables();
    // trails longer than the new length must still fade out: every tile looks at its bytes again
    std::fill(m_fade.begin(), m_fade.end(), uint8_t(m_trail + 1));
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
    m_hashStale[t] = 1;
    m_tileVersion[t] = ++m_version;
}

void World::put(int x, int y, bool on)
{
    uint8_t &cell = m_cur[index(x, y)];
    if (cell == uint8_t(on))
        return;
    cell = on;
    m_display[size_t(y) * m_w + x] = on ? Alive : 0;
    if (m_editDepth > 0)
        m_edit.push_back(uint32_t(y) * uint32_t(m_w) + uint32_t(x));
    touch(tileOf(x, y));
}

void World::beginEdit()
{
    ++m_editDepth;
}

void World::endEdit()
{
    if (m_editDepth == 0 || --m_editDepth > 0 || m_edit.empty())
        return;
    for (const auto &g : m_redo)
        m_historyCells -= g.size();
    m_redo.clear();
    m_historyCells += m_edit.size();
    m_undo.push_back(std::move(m_edit));
    m_edit.clear();
    while (m_undo.size() > 1 && (m_undo.size() > UndoSteps || m_historyCells > UndoCells)) {
        m_historyCells -= m_undo.front().size();
        m_undo.pop_front();
    }
}

void World::set(int x, int y, bool on)
{
    beginEdit();
    put(wrapX(x), wrapY(y), on);
    endEdit();
}

void World::stroke(int x0, int y0, int x1, int y1, bool on)
{
    beginEdit();
    const int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0);
    const int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        put(wrapX(x0), wrapY(y0), on);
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
            const bool on = p.at(px, py);
            if (on || mode == Stamp::Overwrite)
                put(wrapX(x + px), wrapY(y + py), on);
        }
    }
    endEdit();
}

void World::clear()
{
    beginEdit();
    for (int y = 0; y < m_h; ++y)
        for (int x = 0; x < m_w; ++x)
            put(x, y, false);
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
            put(wrapX(x + dx), wrapY(y + dy), double(r >> 11) * 0x1.0p-53 < density);
        }
    }
    endEdit();
}

void World::flip(const std::vector<uint32_t> &cells)
{
    for (const uint32_t i : cells) {
        const int x = int(i % uint32_t(m_w)), y = int(i / uint32_t(m_w));
        uint8_t &cell = m_cur[index(x, y)];
        cell ^= 1;
        m_display[i] = cell ? Alive : 0;
        touch(tileOf(x, y));
    }
}

bool World::undo()
{
    if (m_undo.empty())
        return false;
    std::vector<uint32_t> g = std::move(m_undo.back());
    m_undo.pop_back();
    flip(g);
    m_redo.push_back(std::move(g));
    return true;
}

bool World::redo()
{
    if (m_redo.empty())
        return false;
    std::vector<uint32_t> g = std::move(m_redo.back());
    m_redo.pop_back();
    flip(g);
    m_undo.push_back(std::move(g));
    return true;
}

void World::forgetHistory()
{
    m_undo.clear();
    m_redo.clear();
    m_edit.clear();
    m_historyCells = 0;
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
            if (nx < 0 || nx >= m_w || !other.m_cur[other.index(x, y)])
                continue;
            m_cur[index(nx, ny)] = 1;
            m_display[size_t(ny) * m_w + nx] = Alive;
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
    for (int y = 0; y < m_h; ++y)
        std::copy_n(m_cur.data() + index(0, y), m_w, p.cells.begin() + size_t(y) * m_w);
    return p;
}

// ------------------------------------------------------------------ hashes

uint64_t World::tileHash(int t) const
{
    const int tx = t % m_tx, ty = t / m_tx;
    const int x0 = tx * Tile, x1 = std::min(x0 + Tile, m_w);
    const int y0 = ty * Tile, y1 = std::min(y0 + Tile, m_h);
    uint64_t h = 0x243f6a8885a308d3ULL;
    for (int y = y0; y < y1; ++y) {
        const uint8_t *row = m_cur.data() + index(x0, y);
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

int World::stepTile(int tx, int ty)
{
    const int x0 = tx * Tile, x1 = std::min(x0 + Tile, m_w);
    const int y0 = ty * Tile, y1 = std::min(y0 + Tile, m_h);
    const int n = x1 - x0;
    const uint8_t first = m_trail > 0 ? 1 : 0;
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
            const uint8_t s = m_next18[c * 9 + count[i]];
            out[i] = s;
            changed |= s ^ c;
            const uint8_t d = disp[i];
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
void World::step()
{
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
            const int r = active ? stepTile(tx, ty) : m_fade[t] ? fadeTile(tx, ty) : 0;
            if (r & 1) {
                m_nowChanged[t] = 1;
                m_hashStale[t] = 1;
                m_fade[t] = uint8_t(m_trail + 1);
            } else if (m_fade[t]) {
                --m_fade[t];
            }
            if (r & 2)
                m_tileVersion[t] = version;
        }
    }
    std::swap(m_cur, m_next);
    std::swap(m_changed, m_nowChanged);
    ++m_generation;
}

} // namespace rinne
