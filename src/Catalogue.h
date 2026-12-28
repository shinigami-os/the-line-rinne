#pragma once

#include <QHash>
#include <QObject>
#include <QSize>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <tuple>

namespace rinne {

// The patterns to pick from, by family in the compass's order (north first, clockwise):
//   the add-on's sources, `<dir>/<source>/index.json` and its RLE files, sources in name order (the classics, then
//   the Lexicon: tools/import-patterns.py leaves out of the Lexicon what the classics already have);
//   the Kira patterns, built from the font: "Kira Linux" and "The Line" as a sign and burning, and the real line (33
//   cells), first in "Yours";
//   yours, the RLE (.rle) and plaintext (.cells) files in `yoursDir`, newest first.
// Each family in its own order: spaceships by speed then population, guns by period, puffers by speed then
// period, growth by population, methuselahs by lifespan, still lifes with the eaters first then by population,
// oscillators by period then population; an unknown speed, period or lifespan last.
// Only the patterns of `rule` are listed (a file that states no rule is B3/S23; the Kira patterns go with any rule).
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
    // The world's rule ("B3/S23"); "" lists every pattern.
    Q_PROPERTY(QString rule READ rule WRITE setRule NOTIFY changed)
    // A small spaceship of that rule, heading down (shipOf), as RLE; "" when none is known.
    Q_PROPERTY(QString ship READ ship NOTIFY changed)

public:
    explicit Catalogue(QObject *parent = nullptr);

    QVariantList families() const { return m_families; }
    QStringList dirs() const { return m_dirs; }
    void setDirs(const QStringList &dirs);
    QString yoursDir() const { return m_yoursDir; }
    void setYoursDir(const QString &dir);
    QString rule() const { return m_rule; }
    void setRule(const QString &rule);
    QString ship() const { return m_ship; }

    // The pattern with this id, else the first one with this name (any case), of the world's rule rather than another; or
    // an empty map.
    Q_INVOKABLE QVariantMap pattern(const QString &idOrName) const;
    // The patterns of the world's rule every word of `query` is found in, the closest first: by name, then by group ("p3",
    // "c/4") or family; by what is said about them when there is none. `family`: only that one's, when it has some.
    Q_INVOKABLE QVariantList search(const QString &query, const QString &family = {}) const;
    // A pattern saved to yours under `name` (made unique); its id, or "" when the text is not a pattern.
    Q_INVOKABLE QString saveYours(const QString &name, const QString &rle);
    // Text in the Kira font as RLE: `style` "sign" (a still life) or "burning"; "" when no character can be drawn.
    Q_INVOKABLE QString text(const QString &text, const QString &style) const;
    // A pattern's size in cells (0 x 0 when it is not one).
    Q_INVOKABLE QSize size(const QString &pattern) const;
    Q_INVOKABLE void reload();

    // A rule in one spelling ("b3/s23", "23/3" -> "B3/S23"); "" when it is not one a world can have.
    Q_INVOKABLE static QString normalRule(const QString &rule);

signals:
    void changed();

private:
    struct Item {
        QVariantMap entry;
        QString rule;        // normalised; "" goes with any rule
        std::tuple<double, QString, double, double> key;   // the order within its family
    };

    void list();
    bool listed(const Item &item) const { return m_rule.isEmpty() || item.rule.isEmpty() || item.rule == m_rule; }
    void findShip();

    QStringList m_dirs;
    QString m_yoursDir;
    QString m_rule = QStringLiteral("B3/S23");
    QString m_ship;
    QHash<QString, QList<Item>> m_items;   // by family, sorted
    QVariantList m_families;
    QHash<QString, QVariantMap> m_byId;
};

} // namespace rinne
