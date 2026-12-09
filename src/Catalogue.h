#pragma once

#include <QHash>
#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace rinne {

// The patterns to pick from, by family in the compass's order (north first, clockwise):
//   the add-on's sources, `<dir>/<source>/index.json` and its RLE files (the classics; the Lexicon later);
//   the Kira patterns, built from the font: "Kira Linux" and "The Line" as a sign and burning, and the real line's
//   candidate lengths, first in "Yours";
//   yours, the RLE files in `yoursDir`.
// Each pattern: { id ("<source>/<file name>", "kira/...", "yours/..."), name, family, group (a sub-group: "p2",
// "c/4"...), about, rle, width, height }.
class Catalogue : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QVariantList families READ families NOTIFY changed)   // [{ id, name, patterns: [...] }]
    // Where the sources are: by default the data folders' the-line-addons/rinne/patterns (yours first).
    Q_PROPERTY(QStringList dirs READ dirs WRITE setDirs NOTIFY changed)
    // Yours: by default ~/.local/share/the-line/rinne/yours.
    Q_PROPERTY(QString yoursDir READ yoursDir WRITE setYoursDir NOTIFY changed)

public:
    explicit Catalogue(QObject *parent = nullptr);

    QVariantList families() const { return m_families; }
    QStringList dirs() const { return m_dirs; }
    void setDirs(const QStringList &dirs);
    QString yoursDir() const { return m_yoursDir; }
    void setYoursDir(const QString &dir);

    // The pattern with this id, or an empty map.
    Q_INVOKABLE QVariantMap pattern(const QString &id) const;
    // A pattern saved to yours under `name` (made unique); its id, or "" when the text is not a pattern.
    Q_INVOKABLE QString saveYours(const QString &name, const QString &rle);
    Q_INVOKABLE void reload();

signals:
    void changed();

private:
    QStringList m_dirs;
    QString m_yoursDir;
    QVariantList m_families;
    QHash<QString, QVariantMap> m_byId;
};

} // namespace rinne
