#include "Burn.h"

#include <algorithm>

namespace rinne {

Burn::Burn(int width, int height, uint64_t seed)
    : m_w(std::clamp(width, 1, MaxSide))
    , m_h(std::clamp(height, 1, MaxSide))
    , m_clear(m_w * m_h)
    , m_cells(size_t(m_w) * m_h, Clear)
    , m_count(size_t(m_w) * m_h, 0)
    , m_random(seed)
{
}

void Burn::set(size_t i, State s)
{
    const uint8_t before = m_cells[i];
    if (before == s)
        return;
    m_pending.emplace_back(uint32_t(i), before);
    m_cells[i] = s;
    m_clear += (s == Clear) - (before == Clear);
}

void Burn::land(const Pattern &p, int x, int y)
{
    for (int py = 0; py < p.height; ++py) {
        for (int px = 0; px < p.width; ++px) {
            const int cx = x + px, cy = y + py;
            if (p.at(px, py) && cx >= 0 && cy >= 0 && cx < m_w && cy < m_h)
                set(size_t(cy) * m_w + cx, Alive);
        }
    }
}

bool Burn::landSomewhere(const std::vector<Pattern> &patterns)
{
    if (patterns.empty())
        return false;
    const Pattern p = patterns[m_random() % patterns.size()].transformed(int(m_random() % 8));
    const int margin = 6;   // the room it gets around it
    const int w = p.width + 2 * margin, h = p.height + 2 * margin;
    if (w > m_w || h > m_h)
        return false;
    int bestX = -1, bestY = -1, best = -1;
    for (int t = 0; t < 8; ++t) {
        const int x = int(m_random() % uint64_t(m_w - w + 1)), y = int(m_random() % uint64_t(m_h - h + 1));
        int clear = 0;
        for (int yy = y; yy < y + h; yy += 2)
            for (int xx = x; xx < x + w; xx += 2)
                clear += m_cells[size_t(yy) * m_w + xx] == Clear;
        if (clear > best) {
            best = clear;
            bestX = x;
            bestY = y;
        }
    }
    if (best <= 0)
        return false;
    land(p, bestX + margin, bestY + margin);
    return true;
}

void Burn::step()
{
    std::fill(m_count.begin(), m_count.end(), 0);
    for (int y = 0; y < m_h; ++y) {
        for (int x = 0; x < m_w; ++x) {
            if (m_cells[size_t(y) * m_w + x] != Alive)
                continue;
            for (int dy = -1; dy <= 1; ++dy) {
                const int ny = y + dy;
                if (ny < 0 || ny >= m_h)
                    continue;
                for (int dx = -1; dx <= 1; ++dx) {
                    const int nx = x + dx;
                    if ((dx || dy) && nx >= 0 && nx < m_w)
                        ++m_count[size_t(ny) * m_w + nx];
                }
            }
        }
    }
    for (size_t i = 0; i < m_cells.size(); ++i) {
        const bool alive = m_cells[i] == Alive;
        const uint8_t n = m_count[i];
        if (alive && n != 2 && n != 3)
            set(i, Black);   // a death leaves it black for good
        else if (!alive && n == 3)
            set(i, Alive);
    }
}

void Burn::erode(bool all)
{
    if (all) {
        for (size_t i = 0; i < m_cells.size(); ++i)
            set(i, Black);
        return;
    }
    std::vector<size_t> ring;
    for (int y = 0; y < m_h; ++y) {
        for (int x = 0; x < m_w; ++x) {
            const size_t i = size_t(y) * m_w + x;
            if (m_cells[i] != Clear)
                continue;
            bool touched = false;
            for (int dy = -1; dy <= 1 && !touched; ++dy)
                for (int dx = -1; dx <= 1 && !touched; ++dx) {
                    const int nx = x + dx, ny = y + dy;
                    touched = (dx || dy) && nx >= 0 && ny >= 0 && nx < m_w && ny < m_h
                        && m_cells[size_t(ny) * m_w + nx] != Clear;
                }
            if (touched)
                ring.push_back(i);
        }
    }
    for (const size_t i : ring)
        set(i, Black);
}

void Burn::tick()
{
    m_history.push_back(std::move(m_pending));
    m_pending.clear();
}

bool Burn::back()
{
    // what is not a tick yet goes first, with the last tick
    if (m_history.empty() && m_pending.empty())
        return false;
    std::vector<std::pair<uint32_t, uint8_t>> last = std::move(m_pending);
    m_pending.clear();
    if (!m_history.empty()) {
        last.insert(last.begin(), m_history.back().begin(), m_history.back().end());
        m_history.pop_back();
    }
    for (auto it = last.rbegin(); it != last.rend(); ++it) {
        const uint8_t now = m_cells[it->first];
        m_cells[it->first] = it->second;
        m_clear += (it->second == Clear) - (now == Clear);
    }
    return true;
}

} // namespace rinne
