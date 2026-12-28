#pragma once

#include <cstdint>
#include <string>

namespace rinne {

// A rule as the neighbour counts that give a birth (B) and that let a live cell stay (S): "B3/S23" is Conway's. With more
// than 2 states (the "Generations" family: Brian's Brain is "B2/S/3") a cell that does not stay goes through states - 2
// dying stages before it is empty; meanwhile it counts as no neighbour and nothing is born in it.
struct Rule {
    static constexpr int MaxStates = 128;

    uint16_t birth = 0;     // bit n set: an empty cell with n live neighbours is born
    uint16_t survive = 0;   // bit n set: a live cell with n live neighbours stays alive
    int states = 2;

    static Rule conway() { return {1u << 3, (1u << 2) | (1u << 3), 2}; }
    // "B3/S23", "b36/s23", "B3S23"; with a number of states "B2/S345/4", "B2/S345/C4", "B2S345C4" (C or G); and survival
    // first, as Golly writes the Generations rules: "23/3", "345/2/4". False (and `out` untouched) for anything else.
    static bool parse(const std::string &text, Rule &out);
    std::string text() const;   // "B3/S23", "B2/S345/4" (both read by Golly)
    bool operator==(const Rule &) const = default;
};

} // namespace rinne
