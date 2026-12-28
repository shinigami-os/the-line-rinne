#include "Pattern.h"

#include "Rule.h"

#include <algorithm>
#include <cctype>

namespace rinne {

namespace {

std::string trim(const std::string &s)
{
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a])))
        ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1])))
        --b;
    return s.substr(a, b - a);
}

std::vector<std::string> lines(const std::string &text)
{
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos)
            end = text.size();
        std::string line = text.substr(start, end - start);
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        out.push_back(std::move(line));
        start = end + 1;
    }
    return out;
}

bool parseCount(const std::string &s, int &out)
{
    if (s.empty() || s.size() > 9 || !std::all_of(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; }))
        return false;
    out = std::stoi(s);
    return true;
}

bool fits(int64_t w, int64_t h)
{
    return w >= 0 && h >= 0 && w <= MaxSide && h <= MaxSide && w * h <= MaxCells;
}

// "x = 3, y = 3, rule = B3/S23": x and y are required, other keys are kept or ignored.
bool readHeader(const std::string &line, int &w, int &h, std::string &rule)
{
    bool haveX = false, haveY = false;
    size_t start = 0;
    while (start <= line.size()) {
        size_t end = line.find(',', start);
        if (end == std::string::npos)
            end = line.size();
        const std::string part = line.substr(start, end - start);
        const size_t eq = part.find('=');
        if (eq == std::string::npos)
            return false;
        const std::string key = trim(part.substr(0, eq));
        const std::string value = trim(part.substr(eq + 1));
        if (key == "x")
            haveX = parseCount(value, w);
        else if (key == "y")
            haveY = parseCount(value, h);
        else if (key == "rule")
            rule = value;
        start = end + 1;
    }
    return haveX && haveY;
}

Pattern turned(const Pattern &p)   // a quarter clockwise
{
    Pattern out;
    out.width = p.height;
    out.height = p.width;
    out.cells.assign(p.cells.size(), 0);
    for (int y = 0; y < p.height; ++y)
        for (int x = 0; x < p.width; ++x)
            out.cells[size_t(x) * out.width + (p.height - 1 - y)] = p.at(x, y);
    return out;
}

Pattern mirrored(const Pattern &p)
{
    Pattern out;
    out.width = p.width;
    out.height = p.height;
    out.cells.assign(p.cells.size(), 0);
    for (int y = 0; y < p.height; ++y)
        for (int x = 0; x < p.width; ++x)
            out.cells[size_t(y) * p.width + (p.width - 1 - x)] = p.at(x, y);
    return out;
}

} // namespace

int Pattern::population() const
{
    return int(std::count(cells.begin(), cells.end(), uint8_t(1)));
}

Pattern Pattern::transformed(int symmetry) const
{
    Pattern out = symmetry & 4 ? mirrored(*this) : *this;
    for (int i = 0; i < (symmetry & 3); ++i)
        out = turned(out);
    out.name = name;
    out.rule = rule;
    out.comments = comments;
    return out;
}

Pattern Pattern::trimmed() const
{
    int x0 = width, y0 = height, x1 = -1, y1 = -1;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (at(x, y)) {
                x0 = std::min(x0, x);
                x1 = std::max(x1, x);
                y0 = std::min(y0, y);
                y1 = std::max(y1, y);
            }
        }
    }
    Pattern out;
    out.name = name;
    out.rule = rule;
    out.comments = comments;
    if (x1 < 0)
        return out;
    out.width = x1 - x0 + 1;
    out.height = y1 - y0 + 1;
    out.cells.assign(size_t(out.width) * out.height, 0);
    for (int y = 0; y < out.height; ++y)
        for (int x = 0; x < out.width; ++x)
            out.cells[size_t(y) * out.width + x] = at(x0 + x, y0 + y);
    return out;
}

bool Pattern::sameCells(const Pattern &other) const
{
    return width == other.width && height == other.height && cells == other.cells;
}

Pattern Pattern::line(int length)
{
    Pattern p;
    p.width = std::clamp(length, 1, MaxSide);
    p.height = 1;
    p.cells.assign(size_t(p.width), 1);
    p.name = "Line of " + std::to_string(p.width);
    return p;
}

const std::vector<Pattern> &methuselahs()
{
    static const std::vector<Pattern> all = [] {
        std::vector<Pattern> out;
        for (const char *rle : {
                 "#N R-pentomino\nx = 3, y = 3\nb2o$2ob$bo!",
                 "#N Acorn\nx = 7, y = 3\nbo5b$3bo3b$2o2b3o!",
                 "#N B-heptomino\nx = 4, y = 3\nob2o$3ob$bo!",
                 "#N Pi-heptomino\nx = 3, y = 3\n3o$obo$obo!",
                 "#N Rabbits\nx = 7, y = 3\no3b3o$3o2bob$bo!",
             }) {
            Pattern p;
            if (readRle(rle, p))
                out.push_back(std::move(p));
        }
        return out;
    }();
    return all;
}

bool readRle(const std::string &text, Pattern &out)
{
    Pattern p;
    bool header = false;
    std::string body;
    for (const std::string &raw : lines(text)) {
        const std::string t = trim(raw);
        if (t.empty())
            continue;
        if (t[0] == '#') {
            const char tag = t.size() > 1 ? t[1] : ' ';
            const std::string rest = trim(t.substr(std::min<size_t>(2, t.size())));
            if (tag == 'N')
                p.name = rest;
            else if (tag == 'C' || tag == 'c' || tag == 'O')
                p.comments.push_back(rest);
            continue;
        }
        if (!header) {
            if (t[0] != 'x' || !readHeader(t, p.width, p.height, p.rule))
                return false;
            header = true;
            continue;
        }
        body += t;
        if (t.find('!') != std::string::npos)
            break;
    }
    if (!header || !fits(p.width, p.height))
        return false;
    p.cells.assign(size_t(p.width) * p.height, 0);

    Rule rule;
    const int states = Rule::parse(p.rule, rule) ? rule.states : 2;
    int64_t x = 0, y = 0, run = 0;
    bool haveRun = false;
    int prefix = 0;   // p .. y before a letter: 24 states more each
    for (const char c : body) {
        if (prefix && (c < 'A' || c > 'X'))
            return false;
        if (c >= 'p' && c <= 'y') {
            prefix = 24 * (c - 'p' + 1);
            continue;
        }
        if (c >= '0' && c <= '9') {
            run = run * 10 + (c - '0');
            if (run > MaxCells)
                return false;
            haveRun = true;
            continue;
        }
        if (std::isspace(static_cast<unsigned char>(c)) && !haveRun)
            continue;
        const int64_t n = haveRun ? run : 1;
        run = 0;
        haveRun = false;
        if (c == '!')
            break;
        if (c == 'b' || c == '.') {
            x += n;
            if (x > p.width)
                return false;
        } else if (c == 'o' || (c >= 'A' && c <= 'X')) {
            const int state = c == 'o' ? 1 : prefix + c - 'A' + 1;
            prefix = 0;
            if (y >= p.height || x + n > p.width || state >= states)
                return false;
            std::fill_n(p.cells.begin() + size_t(y * p.width + x), size_t(n), uint8_t(state));
            x += n;
        } else if (c == '$') {
            y += n;
            x = 0;
            if (y > p.height)
                return false;
        } else {
            return false;
        }
    }
    if (prefix)
        return false;
    out = std::move(p);
    return true;
}

bool readPlaintext(const std::string &text, Pattern &out)
{
    Pattern p;
    std::vector<std::string> rows;
    for (std::string line : lines(text)) {
        if (!line.empty() && line[0] == '!') {
            const std::string rest = trim(line.substr(1));
            if (rest.rfind("Name:", 0) == 0)
                p.name = trim(rest.substr(5));
            else if (!rest.empty())
                p.comments.push_back(rest);
            continue;
        }
        while (!line.empty() && std::isspace(static_cast<unsigned char>(line.back())))
            line.pop_back();
        if (line.empty() && rows.empty())
            continue;   // blank lines before the first row are not part of the pattern
        if (!std::all_of(line.begin(), line.end(), [](char c) { return c == '.' || c == 'O' || c == '*'; }))
            return false;
        rows.push_back(line);
    }
    while (!rows.empty() && rows.back().empty())
        rows.pop_back();
    if (rows.empty())
        return false;
    size_t w = 0;
    for (const std::string &r : rows)
        w = std::max(w, r.size());
    if (!fits(int64_t(w), int64_t(rows.size())))
        return false;
    p.width = int(w);
    p.height = int(rows.size());
    p.cells.assign(w * rows.size(), 0);
    for (int y = 0; y < p.height; ++y)
        for (size_t x = 0; x < rows[y].size(); ++x)
            p.cells[size_t(y) * w + x] = rows[y][x] != '.';
    out = std::move(p);
    return true;
}

bool readPattern(const std::string &text, Pattern &out)
{
    for (const std::string &raw : lines(text)) {
        const std::string t = trim(raw);
        if (t.empty())
            continue;
        if (t[0] == '!' || t[0] == '.' || t[0] == 'O' || t[0] == '*')
            return readPlaintext(text, out);
        return readRle(text, out);
    }
    return false;
}

std::string writeRle(const Pattern &p)
{
    std::string out;
    if (!p.name.empty())
        out += "#N " + p.name + "\n";
    for (const std::string &c : p.comments)
        out += "#C " + c + "\n";
    out += "x = " + std::to_string(p.width) + ", y = " + std::to_string(p.height) + ", rule = "
        + (p.rule.empty() ? std::string("B3/S23") : p.rule) + "\n";

    // with dying cells the letters are those of the rules with states: . A B C ... X pA ...
    const bool letters = std::any_of(p.cells.begin(), p.cells.end(), [](uint8_t s) { return s > 1; });
    auto tag = [&](int state) {
        if (!letters)
            return std::string(1, state ? 'o' : 'b');
        if (state == 0)
            return std::string(1, '.');
        const std::string letter(1, char('A' + (state - 1) % 24));
        return state > 24 ? char('p' + (state - 25) / 24) + letter : letter;
    };
    std::string line;
    auto put = [&](int count, const std::string &what) {
        const std::string token = (count > 1 ? std::to_string(count) : std::string()) + what;
        if (line.size() + token.size() > 70) {
            out += line + "\n";
            line.clear();
        }
        line += token;
    };
    int rowsToGo = 0;
    for (int y = 0; y < p.height; ++y) {
        if (y > 0)
            ++rowsToGo;
        int last = -1;
        for (int x = 0; x < p.width; ++x)
            if (p.at(x, y))
                last = x;
        if (last < 0)
            continue;
        if (rowsToGo > 0) {
            put(rowsToGo, "$");
            rowsToGo = 0;
        }
        int x = 0;
        while (x <= last) {
            const uint8_t state = p.at(x, y);
            int n = 0;
            while (x <= last && p.at(x, y) == state) {
                ++n;
                ++x;
            }
            put(n, tag(state));
        }
    }
    put(1, "!");
    out += line + "\n";
    return out;
}

} // namespace rinne
