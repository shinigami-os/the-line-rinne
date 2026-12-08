#pragma once

#include <array>
#include <cstdint>
#include <unordered_map>

namespace rinne {

// Tells when a world repeats itself, from one hash per generation.
// A hash seen again within the last Window generations makes a candidate period p; it counts once p more generations
// repeat too (so a hash collision is never taken for a repeat). A closed world that repeated once repeats for ever,
// until it is edited (reset() then), so a period, once found, is a fact. What escapes it is only the other side:
// periods longer than Window, and worlds that never repeat (a glider crossing a big torus): those are simply alive.
class Settle {
public:
    static constexpr int Window = 1024;

    void reset();
    // After each generation: its number and the world's hash. Returns the period once it is confirmed, 0 until then.
    // Generations must follow each other; a gap starts over.
    int feed(uint64_t generation, uint64_t hash);
    int period() const { return m_period; }

private:
    uint64_t hashAt(uint64_t generation) const { return m_ring[generation % Window]; }

    std::array<uint64_t, Window> m_ring {};
    std::array<uint64_t, Window> m_ringGeneration {};
    std::unordered_map<uint64_t, uint64_t> m_seen;   // hash -> the last generation it was seen at, within the window
    uint64_t m_fed = 0;
    uint64_t m_last = 0;
    int m_candidate = 0;
    int m_matches = 0;
    int m_period = 0;
};

} // namespace rinne
