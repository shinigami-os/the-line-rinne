#include "Catalogue.h"

#include "Font.h"
#include "Pattern.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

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
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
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

QVariantMap Catalogue::pattern(const QString &id) const
{
    return m_byId.value(id);
}

void Catalogue::reload()
{
    QHash<QString, QVariantList> byFamily;
    QHash<QString, QVariantMap> byId;
    auto add = [&](const QVariantMap &e) {
        const QString id = e.value(QStringLiteral("id")).toString();
        if (byId.contains(id))
            return;   // the first folder wins (yours before the system's)
        byId.insert(id, e);
        byFamily[e.value(QStringLiteral("family")).toString()].append(e);
    };

    // the Kira patterns, at the head of Yours
    const QString kira = QStringLiteral("Kira");
    for (const auto &[text, slug] : {std::pair {"Kira Linux", "kira-linux"}, {"The Line", "the-line"}}) {
        for (const auto &[style, suffix, what] : {std::tuple {TextStyle::Sign, "sign", "a still life until something hits it"},
                 {TextStyle::Burning, "burning", "dissolves into life when played"}}) {
            Pattern p = textPattern(text, style);
            p.name = std::string(text) + " (" + suffix + ")";
            add(entry(QStringLiteral("kira/%1-%2").arg(QLatin1String(slug), QLatin1String(suffix)), p,
                QStringLiteral("yours"), kira, QString::fromLatin1(what)));
        }
    }
    for (const int length : {10, 33, 72}) {
        Pattern p = Pattern::line(length);
        p.name = "The real line, " + std::to_string(length);
        add(entry(QStringLiteral("kira/line-%1").arg(length), p, QStringLiteral("yours"), kira,
            QStringLiteral("a line of %1 cells, as the line under the screen's top").arg(length)));
    }

    // yours
    const QDir yours(m_yoursDir);
    for (const QString &file : yours.entryList({QStringLiteral("*.rle")}, QDir::Files, QDir::Name)) {
        Pattern p;
        if (!readPattern(readText(yours.filePath(file)).toStdString(), p))
            continue;
        if (p.name.empty())
            p.name = QFileInfo(file).completeBaseName().toStdString();
        add(entry(QStringLiteral("yours/") + QFileInfo(file).completeBaseName(), p, QStringLiteral("yours"),
            QStringLiteral("saved"), QString()));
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
                add(entry(source + QLatin1Char('/') + QFileInfo(file).completeBaseName(), p,
                    o.value(QStringLiteral("family")).toString(), o.value(QStringLiteral("group")).toString(),
                    QString::fromStdString(about)));
            }
        }
    }

    m_families.clear();
    for (const auto &[id, name] : Families)
        m_families.append(QVariantMap {{QStringLiteral("id"), id}, {QStringLiteral("name"), name},
            {QStringLiteral("patterns"), byFamily.value(id)}});
    m_byId = std::move(byId);
    emit changed();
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
