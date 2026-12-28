#include "Catalogue.h"

#include "Font.h"
#include "Pattern.h"
#include "World.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <limits>
#include <utility>
#include <vector>

namespace rinne {

namespace {

// The compass's points, north first, clockwise.
const QList<QPair<QString, QString>> Families = {
    {QStringLiteral("spaceships"), QStringLiteral("Spaceships")},
    {QStringLiteral("guns"), QStringLiteral("Guns")},
    {QStringLiteral("puffers"), QStringLiteral("Puffers & rakes")},
    {QStringLiteral("growth"), QStringLiteral("Growth")},
    {QStringLiteral("methuselahs"), QStringLiteral("Methuselahs")},
    {QStringLiteral("yours"), QStringLiteral("Yours")},
    {QStringLiteral("still"), QStringLiteral("Still lifes & eaters")},
    {QStringLiteral("oscillators"), QStringLiteral("Oscillators & reflectors")},
};

QVariantMap entry(const QString &id, const Pattern &p, const QString &family, const QString &group, const QString &about)
{
    return {{QStringLiteral("id"), id}, {QStringLiteral("name"), QString::fromStdString(p.name)},
        {QStringLiteral("family"), family}, {QStringLiteral("group"), group}, {QStringLiteral("about"), about},
        {QStringLiteral("rle"), QString::fromStdString(writeRle(p))}, {QStringLiteral("width"), p.width},
        {QStringLiteral("height"), p.height}};
}

QString readText(const QString &path)
{
    // the largest pattern shipped is far under this: a file that big in the user's folder is something else
    constexpr qint64 maxSize = 4 * 1024 * 1024;
    QFile f(path);
    return f.size() <= maxSize && f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

// A speed group as a fraction of c: "c/4" 0.25, "2c/5" 0.4, "(2,1)c/6" 1/6; 0 when the group is not a speed.
double speedOf(const QString &group)
{
    static const QRegularExpression re(QStringLiteral("^(?:\\(\\d+,\\d+\\))?(\\d*)c(?:/(\\d+))?$"));
    const QRegularExpressionMatch m = re.match(group);
    if (!m.hasMatch())
        return 0;
    const double n = m.captured(1).isEmpty() ? 1 : m.captured(1).toDouble();
    const double d = m.captured(2).isEmpty() ? 1 : m.captured(2).toDouble();
    return d > 0 ? n / d : 0;
}

// A period group: "p30" 30; 0 when the group is not one.
double periodOf(const QString &group)
{
    static const QRegularExpression re(QStringLiteral("^p(\\d+)$"));
    const QRegularExpressionMatch m = re.match(group);
    return m.hasMatch() ? m.captured(1).toDouble() : 0;
}

// Unknown (0) sorts last.
double known(double v)
{
    return v > 0 ? v : std::numeric_limits<double>::max();
}

std::tuple<double, QString, double, double> sortKey(const QString &family, const QString &group, double speed,
    double period, double lifespan, double population)
{
    if (family == QLatin1String("spaceships"))
        return {-speed, group, population, 0};
    if (family == QLatin1String("guns"))
        return {known(period), QString(), population, 0};
    if (family == QLatin1String("puffers"))
        return {-speed, group, known(period), population};
    if (family == QLatin1String("growth"))
        return {population, QString(), 0, 0};
    if (family == QLatin1String("methuselahs"))
        return {known(lifespan), QString(), population, 0};
    if (family == QLatin1String("still"))
        return {group == QLatin1String("eaters") ? 0 : 1, QString(), population, 0};
    if (family == QLatin1String("oscillators"))
        return {known(period), QString(), population, 0};
    return {0, QString(), 0, 0};
}

// The rule a file's pattern goes with: the one it states, B3/S23 when it states none; one that is not a life-like rule
// matches no world.
QString fileRule(const std::string &rule)
{
    if (rule.empty())
        return QStringLiteral("B3/S23");
    const QString r = Catalogue::normalRule(QString::fromStdString(rule));
    return r.isEmpty() ? QStringLiteral("?") + QString::fromStdString(rule) : r;
}

// What a search compares: lower case, "Kok's" as "koks", "R-pentomino" as "r pentomino".
QString folded(QString text)
{
    return text.toCaseFolded().remove(QLatin1Char('\'')).replace(QLatin1Char('-'), QLatin1Char(' ')).simplified();
}

bool startsAWord(const QString &text, const QString &w)
{
    const QStringList words = text.split(QLatin1Char(' '));
    return std::any_of(words.begin(), words.end(), [&](const QString &t) { return t.startsWith(w); });
}

constexpr int OnlySaid = 7;

// How close a pattern is to what was typed, 0 the closest; OnlySaid: some word is only in what is said about it; -1: some
// word is found nowhere. One letter is only looked for in the names, two in the groups too: anything else would list
// nearly every pattern.
int closeness(const QVariantMap &e, const QString &familyName, const QString &query, const QStringList &words)
{
    const QString name = folded(e.value(QStringLiteral("name")).toString());
    const QString group = folded(e.value(QStringLiteral("group")).toString());
    auto all = [&](auto found) { return std::all_of(words.begin(), words.end(), found); };
    auto named = [&](const QString &w) { return name.contains(w); };
    if (name == query)
        return 0;
    if (group == query)
        return 1;   // "p3" before "P37 ..."
    if (name.startsWith(query))
        return 2;
    if (all([&](const QString &w) { return startsAWord(name, w); }))
        return 3;
    if (all(named))
        return 4;
    if (all([&](const QString &w) { return named(w) || group == w; }))
        return 5;
    const QString family = folded(familyName);
    auto sorted = [&](const QString &w) {
        return named(w) || (w.size() >= 2 && group.contains(w)) || (w.size() >= 3 && startsAWord(family, w));
    };
    if (all(sorted))
        return 6;
    const QString about = folded(e.value(QStringLiteral("about")).toString());
    return all([&](const QString &w) { return sorted(w) || (w.size() >= 3 && about.contains(w)); }) ? OnlySaid : -1;
}

} // namespace

Catalogue::Catalogue(QObject *parent)
    : QObject(parent)
    , m_dirs(QStandardPaths::locateAll(QStandardPaths::GenericDataLocation,
          QStringLiteral("the-line-addons/rinne/patterns"), QStandardPaths::LocateDirectory))
    , m_yoursDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
          + QStringLiteral("/the-line/rinne/yours"))
{
    reload();
}

void Catalogue::setDirs(const QStringList &dirs)
{
    if (dirs == m_dirs)
        return;
    m_dirs = dirs;
    reload();
}

void Catalogue::setYoursDir(const QString &dir)
{
    if (dir == m_yoursDir)
        return;
    m_yoursDir = dir;
    reload();
}

void Catalogue::setRule(const QString &rule)
{
    const QString r = normalRule(rule);
    if (r == m_rule)
        return;
    m_rule = r;
    list();
    emit changed();
}

QString Catalogue::normalRule(const QString &rule)
{
    const QString text = rule.trimmed();
    Rule r;
    if (Rule::parse(text.toStdString(), r))
        return QString::fromStdString(r.text());
    // the older spelling, survival first: "23/3"
    static const QRegularExpression old(QStringLiteral("^([0-8]*)/([0-8]*)$"));
    const QRegularExpressionMatch m = old.match(text);
    if (m.hasMatch() && Rule::parse("B" + m.captured(2).toStdString() + "/S" + m.captured(1).toStdString(), r))
        return QString::fromStdString(r.text());
    return {};
}

QVariantMap Catalogue::pattern(const QString &idOrName) const
{
    if (const auto it = m_byId.constFind(idOrName); it != m_byId.cend())
        return *it;
    for (const auto &[family, name] : Families)
        for (const Item &i : m_items.value(family))
            if (i.entry.value(QStringLiteral("name")).toString().compare(idOrName, Qt::CaseInsensitive) == 0)
                return i.entry;
    return {};
}

QVariantList Catalogue::search(const QString &query, const QString &family) const
{
    const QString q = folded(query);
    if (q.isEmpty())
        return {};
    const QStringList words = q.split(QLatin1Char(' '));
    std::vector<std::pair<int, QVariantMap>> found[2][2];   // [only said about it][of another family than `family`]
    for (const QVariant &f : m_families) {
        const QVariantMap map = f.toMap();
        const QString name = map.value(QStringLiteral("name")).toString();
        const bool other = !family.isEmpty() && map.value(QStringLiteral("id")).toString() != family;
        for (const QVariant &p : map.value(QStringLiteral("patterns")).toList()) {
            const QVariantMap e = p.toMap();
            if (const int c = closeness(e, name, q, words); c >= 0)
                found[c == OnlySaid][other].emplace_back(c, e);
        }
    }
    QVariantList out;
    for (auto *list : {&found[0][0], &found[0][1], &found[1][0], &found[1][1]}) {
        if (list->empty())
            continue;
        std::stable_sort(list->begin(), list->end(), [](const auto &a, const auto &b) { return a.first < b.first; });
        for (auto &[c, e] : *list)
            out.append(std::move(e));
        break;
    }
    return out;
}

void Catalogue::reload()
{
    QHash<QString, QList<Item>> items;
    QHash<QString, QVariantMap> byId;
    auto add = [&](const QVariantMap &e, const QString &rule, const std::tuple<double, QString, double, double> &key) {
        const QString id = e.value(QStringLiteral("id")).toString();
        if (byId.contains(id))
            return;   // the first folder wins (yours before the system's)
        byId.insert(id, e);
        items[e.value(QStringLiteral("family")).toString()].append({e, rule, key});
    };

    // the Kira patterns, at the head of Yours, with any rule
    const QString kira = QStringLiteral("Kira");
    int order = 0;
    for (const auto &[text, slug] : {std::pair {"Kira Linux", "kira-linux"}, {"The Line", "the-line"}}) {
        for (const auto &[style, suffix, what] : {std::tuple {TextStyle::Sign, "sign", "a still life until something hits it"},
                 {TextStyle::Burning, "burning", "dissolves into life when played"}}) {
            Pattern p = textPattern(text, style);
            p.name = std::string(text) + " (" + suffix + ")";
            add(entry(QStringLiteral("kira/%1-%2").arg(QLatin1String(slug), QLatin1String(suffix)), p,
                    QStringLiteral("yours"), kira, QString::fromLatin1(what)),
                QString(), {0, QString(), order++, 0});
        }
    }
    // the real line: 33 cells (the owner's pick, 2026-12-10), which unfold symmetrically for about 580 generations
    Pattern line = Pattern::line(33);
    line.name = "The real line";
    add(entry(QStringLiteral("kira/real-line"), line, QStringLiteral("yours"), kira,
            QStringLiteral("a line of 33 cells, as the line under the screen's top: it unfolds for about 580 generations")),
        QString(), {0, QString(), order++, 0});

    // yours, newest first
    for (const QFileInfo &file : QDir(m_yoursDir).entryInfoList({QStringLiteral("*.rle"), QStringLiteral("*.cells")},
             QDir::Files, QDir::Name)) {
        Pattern p;
        if (!readPattern(readText(file.filePath()).toStdString(), p))
            continue;
        if (p.name.empty())
            p.name = file.completeBaseName().toStdString();
        add(entry(QStringLiteral("yours/") + file.completeBaseName(), p, QStringLiteral("yours"), QStringLiteral("saved"),
                QString::fromStdString(p.comments.empty() ? std::string() : p.comments.front())),
            fileRule(p.rule), {1, QString(), -double(file.lastModified().toMSecsSinceEpoch()), 0});
    }

    // the sources
    for (const QString &dir : std::as_const(m_dirs)) {
        const QDir root(dir);
        for (const QString &source : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
            const QDir src(root.filePath(source));
            const QJsonArray list = QJsonDocument::fromJson(readText(src.filePath(QStringLiteral("index.json"))).toUtf8())
                                        .object().value(QStringLiteral("patterns")).toArray();
            for (const QJsonValue &v : list) {
                const QJsonObject o = v.toObject();
                const QString file = o.value(QStringLiteral("file")).toString();
                Pattern p;
                if (file.isEmpty() || !readPattern(readText(src.filePath(file)).toStdString(), p))
                    continue;
                p.name = o.value(QStringLiteral("name")).toString(QString::fromStdString(p.name)).toStdString();
                const std::string about = p.comments.empty() ? std::string() : p.comments.front();
                const QString family = o.value(QStringLiteral("family")).toString();
                const QString group = o.value(QStringLiteral("group")).toString();
                double speed = o.value(QStringLiteral("speed")).toDouble();
                if (speed <= 0)
                    speed = speedOf(group);
                double period = o.value(QStringLiteral("period")).toDouble();
                if (period <= 0)
                    period = o.value(QStringLiteral("check")).toObject().value(QStringLiteral("period")).toDouble();
                if (period <= 0)
                    period = periodOf(group);
                add(entry(source + QLatin1Char('/') + QFileInfo(file).completeBaseName(), p, family, group,
                        QString::fromStdString(about)),
                    fileRule(p.rule),
                    sortKey(family, group, speed, period, o.value(QStringLiteral("lifespan")).toDouble(), p.population()));
            }
        }
    }

    for (QList<Item> &family : items)
        std::stable_sort(family.begin(), family.end(), [](const Item &a, const Item &b) { return a.key < b.key; });
    m_items = std::move(items);
    m_byId = std::move(byId);
    list();
    emit changed();
}

void Catalogue::list()
{
    m_families.clear();
    for (const auto &[id, name] : Families) {
        QVariantList patterns;
        for (const Item &i : m_items.value(id))
            if (m_rule.isEmpty() || i.rule.isEmpty() || i.rule == m_rule)
                patterns.append(i.entry);
        m_families.append(QVariantMap {{QStringLiteral("id"), id}, {QStringLiteral("name"), name},
            {QStringLiteral("patterns"), patterns}});
    }
}

QString Catalogue::text(const QString &text, const QString &style) const
{
    Pattern p = textPattern(text.toStdString(), style == QLatin1String("burning") ? TextStyle::Burning : TextStyle::Sign);
    p.name = text.toStdString();
    return p.width == 0 ? QString() : QString::fromStdString(writeRle(p));
}

QSize Catalogue::size(const QString &pattern) const
{
    Pattern p;
    return readPattern(pattern.toStdString(), p) ? QSize(p.width, p.height) : QSize();
}

QString Catalogue::saveYours(const QString &name, const QString &rle)
{
    Pattern p;
    if (!readPattern(rle.toStdString(), p))
        return {};
    const QString title = name.trimmed().isEmpty() ? QStringLiteral("Pattern") : name.trimmed();
    QString slug = title.toLower().replace(QRegularExpression(QStringLiteral("[^a-z0-9]+")), QStringLiteral("-"));
    slug.remove(QRegularExpression(QStringLiteral("^-+|-+$")));
    if (slug.isEmpty())
        slug = QStringLiteral("pattern");
    QDir().mkpath(m_yoursDir);
    QString file = slug;
    for (int n = 2; QFile::exists(QDir(m_yoursDir).filePath(file + QStringLiteral(".rle"))); ++n)
        file = slug + QLatin1Char('-') + QString::number(n);
    p.name = title.toStdString();
    QSaveFile f(QDir(m_yoursDir).filePath(file + QStringLiteral(".rle")));
    const std::string text = writeRle(p);
    if (!f.open(QIODevice::WriteOnly) || f.write(text.data(), qint64(text.size())) < 0 || !f.commit())
        return {};
    reload();
    return QStringLiteral("yours/") + file;
}

} // namespace rinne
