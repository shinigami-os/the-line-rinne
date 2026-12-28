#include "Rule.h"

#include <cctype>

namespace rinne {

bool Rule::parse(const std::string &text, Rule &out)
{
    Rule r;
    size_t i = 0;
    auto next = [&](char lower) {   // skips it when it is there
        const bool there = i < text.size() && std::tolower(static_cast<unsigned char>(text[i])) == lower;
        i += there;
        return there;
    };
    auto counts = [&](uint16_t &mask) {
        while (i < text.size() && text[i] >= '0' && text[i] <= '8')
            mask |= uint16_t(1u << (text[i++] - '0'));
    };
    const bool letters = next('b');
    counts(letters ? r.birth : r.survive);
    const bool slash = next('/');
    if (letters ? !next('s') : !slash)
        return false;
    counts(letters ? r.survive : r.birth);
    if (i < text.size()) {
        const bool second = next('/');
        if (!next('c') && !next('g') && !second)
            return false;
        const size_t start = i;
        r.states = 0;
        while (i < text.size() && text[i] >= '0' && text[i] <= '9' && r.states <= MaxStates)
            r.states = r.states * 10 + (text[i++] - '0');
        if (i == start || i < text.size() || r.states < 2 || r.states > MaxStates)
            return false;
    }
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
    if (states > 2)
        s += "/" + std::to_string(states);
    return s;
}

} // namespace rinne
