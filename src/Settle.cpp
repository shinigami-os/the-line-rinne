#include "Settle.h"

namespace rinne {

void Settle::reset()
{
    m_seen.clear();
    m_fed = 0;
    m_candidate = 0;
    m_matches = 0;
    m_period = 0;
}

int Settle::feed(uint64_t generation, uint64_t hash)
{
    if (m_fed > 0 && generation != m_last + 1)
        reset();
    const size_t slot = generation % Window;
    // the generation this slot held leaves the window
    if (m_fed >= uint64_t(Window)) {
        const auto old = m_seen.find(m_ring[slot]);
        if (old != m_seen.end() && old->second == m_ringGeneration[slot])
            m_seen.erase(old);
    }

    // hashAt(generation - p) is still in the ring here (this slot is only written below)
    auto repeats = [&](int p) { return uint64_t(p) <= m_fed && hashAt(generation - uint64_t(p)) == hash; };
    if (m_period > 0) {
        if (!repeats(m_period)) {
            m_period = 0;
            m_candidate = 0;
        }
    } else if (m_candidate > 0) {
        if (!repeats(m_candidate)) {
            m_candidate = 0;
        } else if (++m_matches > m_candidate) {
            m_period = m_candidate;
        }
    }
    if (m_period == 0 && m_candidate == 0) {
        const auto seen = m_seen.find(hash);
        if (seen != m_seen.end() && generation - seen->second <= uint64_t(Window)) {
            m_candidate = int(generation - seen->second);
            m_matches = 1;
        }
    }

    m_ring[slot] = hash;
    m_ringGeneration[slot] = generation;
    m_seen[hash] = generation;
    m_last = generation;
    ++m_fed;
    return m_period;
}

} // namespace rinne
