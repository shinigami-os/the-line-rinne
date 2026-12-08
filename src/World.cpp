#include "World.h"

#include <algorithm>
#include <cctype>

namespace rinne {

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
    : m_w(std::max(1, width))
    , m_h(std::max(1, height))
    , m_stride(m_w + 2)
    , m_tx((m_w + Tile - 1) / Tile)
    , m_ty((m_h + Tile - 1) / Tile)
    , m_cur(size_t(m_stride) * (m_h + 2), 0)
    , m_next(m_cur.size(), 0)
    , m_display(size_t(m_w) * m_h, 0)
    , m_changed(size_t(m_tx) * m_ty, 1)
    , m_fade(m_changed.size(), 0)
    , m_dirty(m_changed.size(), 1)
    , m_nowChanged(m_changed.size(), 0)
{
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

void World::touch(int x, int y)
{
    const int t = (y / Tile) * m_tx + x / Tile;
    m_changed[t] = 1;
    m_dirty[t] = 1;
}

void World::set(int x, int y, bool on)
{
    x = wrapX(x);
    y = wrapY(y);
    m_cur[index(x, y)] = on;
    m_display[size_t(y) * m_w + x] = on ? Alive : 0;
    touch(x, y);
}

void World::clear()
{
    std::fill(m_cur.begin(), m_cur.end(), 0);
    std::fill(m_display.begin(), m_display.end(), 0);
    std::fill(m_changed.begin(), m_changed.end(), 1);
    std::fill(m_dirty.begin(), m_dirty.end(), 1);
    std::fill(m_fade.begin(), m_fade.end(), 0);
}

void World::soup(double density, uint64_t seed)
{
    uint64_t s = seed;
    auto next = [&s]() {   // splitmix64
        uint64_t z = (s += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    };
    for (int y = 0; y < m_h; ++y) {
        for (int x = 0; x < m_w; ++x) {
            const bool on = double(next() >> 11) * 0x1.0p-53 < density;
            m_cur[index(x, y)] = on;
            m_display[size_t(y) * m_w + x] = on ? Alive : 0;
        }
    }
    std::fill(m_changed.begin(), m_changed.end(), 1);
    std::fill(m_dirty.begin(), m_dirty.end(), 1);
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

void World::clearDirty()
{
    std::fill(m_dirty.begin(), m_dirty.end(), 0);
}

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
                m_fade[t] = uint8_t(m_trail + 1);
            } else if (m_fade[t]) {
                --m_fade[t];
            }
            if (r & 2)
                m_dirty[t] = 1;
        }
    }
    std::swap(m_cur, m_next);
    std::swap(m_changed, m_nowChanged);
    ++m_generation;
}

} // namespace rinne
