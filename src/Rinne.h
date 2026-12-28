#pragma once

#include "Beat.h"
#include "Layout.h"
#include "Runner.h"

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPoint>
#include <QPointF>
#include <QSize>
#include <QStringList>
#include <QThread>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <functional>
#include <memory>
#include <vector>

namespace rinne {

// What a screen shows: its world (by group index), the part of it, and the screen's own size in logical px. Group -1:
// the screen shows no world.
struct Placement {
    int group = -1;
    ViewPlan view;
    QSize screen;
};

// The worlds, shared by every view: one per link group, laid out from the screens, all stepped on one worker thread.
// The shell sets the screens and the settings; the views find their part of a world with placement().
//   A world runs while it plays and some view of it draws (setViewDrawing): a covered screen's world rests unless
//   another screen still shows it.
//   A layout change keeps the cells that still lie on a screen. At start (and for a world whose cell size changed) each
//   world is filled as `start` says: "last" reads it back from `stateDir` (where it was on the screens), "random" a soup,
//   "empty" nothing. A fresh install (nothing saved yet) starts with "Kira Linux" burning in the middle of the primary
//   screen. Saved when it stops playing, every 10 minutes while it plays, and as the shell ends.
//   A world that repeats (all of it, or what the screens show) for `settledDelay` seconds of running gets a methuselah,
//   when `settled` is "add".
class Rinne : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // [{ name, x, y, width, height }] in the compositor's logical px: the screens that show Rinne
    Q_PROPERTY(QVariantList screens READ screens WRITE setScreens NOTIFY screensChanged)
    Q_PROPERTY(QStringList ownWorld READ ownWorld WRITE setOwnWorld NOTIFY ownWorldChanged)
    Q_PROPERTY(int cell READ cell WRITE setCell NOTIFY cellChanged)   // logical px, 4 .. 32
    Q_PROPERTY(bool playing READ playing WRITE setPlaying NOTIFY playingChanged)
    Q_PROPERTY(int speed READ speed WRITE setSpeed NOTIFY speedChanged)   // generations per second, 1 .. 60
    Q_PROPERTY(int trail READ trail WRITE setTrail NOTIFY trailChanged)   // generations, 0 .. 15
    // "B3/S23", "B2/S/3" (Rule::parse; anything else is refused). A rule with dying states shows them instead of a trail.
    Q_PROPERTY(QString rule READ rule WRITE setRule NOTIFY ruleChanged)
    Q_PROPERTY(QString start MEMBER m_start NOTIFY settingsChanged)   // "last", "random", "empty"
    Q_PROPERTY(double density MEMBER m_density NOTIFY settingsChanged)   // of a random soup
    Q_PROPERTY(QString primaryScreen MEMBER m_primaryScreen NOTIFY settingsChanged)
    Q_PROPERTY(QString stateDir MEMBER m_stateDir NOTIFY settingsChanged)   // "" saves nothing
    Q_PROPERTY(QString settled MEMBER m_settled NOTIFY settingsChanged)   // "add" or "keep"
    Q_PROPERTY(int settledDelay MEMBER m_settledDelay NOTIFY settingsChanged)   // seconds of running
    // The editor is open: the worlds keep a longer past to go back over.
    Q_PROPERTY(bool editing READ editing WRITE setEditing NOTIFY editingChanged)

public:
    explicit Rinne(QObject *parent = nullptr);
    ~Rinne() override;

    QVariantList screens() const { return m_screens; }
    void setScreens(const QVariantList &screens);
    QStringList ownWorld() const { return m_ownWorld; }
    void setOwnWorld(const QStringList &names);
    int cell() const { return m_cell; }
    void setCell(int cell);
    bool playing() const { return m_playing; }
    void setPlaying(bool on);
    int speed() const { return m_speed; }
    void setSpeed(int generationsPerSecond);
    int trail() const { return m_trail; }
    void setTrail(int generations);
    int fade() const { return m_rule.states > 2 ? m_rule.states - 2 : m_trail; }   // World::fade of every world
    QString rule() const { return QString::fromStdString(m_rule.text()); }
    void setRule(const QString &text);
    bool editing() const { return m_editing; }
    void setEditing(bool on);

    // `by` drives the worlds (the add-on's shell object). When the last one holding them is gone (the add-on let go of),
    // every world stops and leaves its screens. A shell reload makes the new one before it destroys the old one.
    Q_INVOKABLE void hold(QObject *by);

    // Every world: a random soup over all of it, nothing at all, one generation, written to stateDir.
    Q_INVOKABLE void soup(double density);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void step();
    Q_INVOKABLE void save();
    // Editing the world a screen shows, in that screen's cells: (0, 0) is its first cell (which the screen's edge may
    // cut), and cells past its edges are the world's next ones. Edits between beginEdit and endEdit are one step of the
    // history (undo, redo).
    Q_INVOKABLE int groupOf(const QString &screen) const { return placement(screen).group; }   // -1: not a Rinne screen
    Q_INVOKABLE QStringList screensOf(int group) const;
    Q_INVOKABLE QSize worldSize(const QString &screen) const;   // its world in cells, 0 x 0: not a Rinne screen
    // Its world, then the screens on it, where they are in that screen's cells: [{ screen ("" for the world), x, y,
    // width, height }]; empty: not a Rinne screen.
    Q_INVOKABLE QVariantList viewsOf(const QString &screen) const;
    Q_INVOKABLE QPoint cellAt(const QString &screen, qreal x, qreal y) const;   // the cell under a point (logical px)
    Q_INVOKABLE QPointF pointOf(const QString &screen, int x, int y) const;    // where that cell's top-left is drawn
    Q_INVOKABLE bool aliveAt(const QString &screen, int x, int y) const;
    Q_INVOKABLE void beginEdit(const QString &screen);
    Q_INVOKABLE void endEdit(const QString &screen);
    Q_INVOKABLE void stroke(const QString &screen, int x0, int y0, int x1, int y1, bool on);
    // A pattern (RLE or plaintext), turned (`symmetry`, 0 .. 7), its top-left at cell (x, y). `overwrite`: its whole
    // rectangle, dead cells too; otherwise only its live cells are added.
    Q_INVOKABLE bool stamp(const QString &pattern, const QString &screen, int x, int y, int symmetry = 0,
        bool overwrite = false);
    // The same, its live cells added, for what nobody made by hand (a toast's spaceship): undo leaves it there.
    Q_INVOKABLE bool drop(const QString &pattern, const QString &screen, int x, int y, int symmetry = 0);
    Q_INVOKABLE void undo(const QString &screen);
    Q_INVOKABLE void redo(const QString &screen);
    // That world alone, one generation on; or back over the last ones, as they were, edits included (World::back): then
    // it goes on over the same ones until something is edited.
    Q_INVOKABLE void stepWorld(const QString &screen);
    Q_INVOKABLE void back(const QString &screen, int generations = 1);
    Q_INVOKABLE int past(const QString &screen) const;   // how many it can go back
    // The cells of a rectangle as RLE, cut to those that are not empty; "" when all are.
    Q_INVOKABLE QString copy(const QString &screen, int x, int y, int width, int height) const;
    Q_INVOKABLE void soupAt(const QString &screen, int x, int y, int width, int height);   // at `density`
    Q_INVOKABLE void clearWorld(const QString &screen);
    // A methuselah (or a little soup: lifeFor) where a world shows the least life: what a settled world gets.
    Q_INVOKABLE void addLife(int group);
    // The music visualiser's bars as they come (Beat): each bass hit drops a small soup somewhere on a screen that draws.
    Q_INVOKABLE void hear(const QList<qreal> &bars);

    // What the dashboard shows, one map per world: screens, generation, population, generationsPerSecond (measured since
    // the previous call), stepMs (the last step), running, framesPerSecond { screen: frames its views drew a second }.
    Q_INVOKABLE QVariantList figures();

    // A view drawing `screen` (`on`), or not any more. A world runs only while some view of it draws.
    void setViewDrawing(const QObject *view, const QString &screen, bool on);
    // A view drew a frame of `screen` (counted for figures(); called while the GUI thread waits for the scene graph).
    void frameDrawn(const QString &screen) { ++m_frames[screen]; }

    Placement placement(const QString &screen) const;
    std::shared_ptr<const Snapshot> snapshot(int group) const;
    // The runner of a group, for the tests: one keeps its world as long as its group keeps its size.
    Runner *runner(int group) const;
    // Whether a group's world is stepping now (it plays and some view of it draws).
    bool running(int group) const;

signals:
    void screensChanged();
    void ownWorldChanged();
    void cellChanged();
    void playingChanged();
    void speedChanged();
    void trailChanged();
    void ruleChanged();
    void editingChanged();
    void settingsChanged();
    // The worlds or what each screen shows of them changed: views look up their placement again.
    void layoutChanged();
    // A world has a new snapshot (a generation or an edit).
    void published(int group);

private:
    void replan();
    void fill();
    void updateRunning();
    void settle(int group);
    void forEach(const std::function<void(World &)> &edit);
    bool stampAs(World::Stamp mode, const QString &pattern, const QString &screen, int x, int y, int symmetry);
    std::function<void(World &)> keepPast() const;
    QString fileOf(int group) const;
    Place placeOf(int group) const;

    QVariantList m_screens;
    QStringList m_ownWorld;
    int m_cell = 8;
    bool m_playing = false;
    int m_speed = 10;
    int m_trail = 0;
    Rule m_rule = Rule::conway();
    QString m_start = QStringLiteral("last");
    double m_density = 0.3;
    QString m_primaryScreen;
    QString m_stateDir;
    QString m_settled = QStringLiteral("add");
    int m_settledDelay = 30;
    bool m_editing = false;

    std::vector<ScreenRect> m_rects;
    LayoutPlan m_plan;
    int m_planCell = 0;                    // the cell size m_plan was made with
    std::vector<Runner *> m_runners;       // one per group of m_plan, living on m_thread
    std::vector<bool> m_running;           // what each runner was last told
    std::vector<uint8_t> m_toFill;         // made empty, to be filled once the settings are all in (Fill, Rinne.cpp)
    std::vector<uint64_t> m_settledSince;  // the generation a group was first seen repeating, NotSettled when it is not
    bool m_filledOnce = false;             // the first worlds were filled: later ones carry the old cells over
    QHash<const QObject *, QString> m_drawing;   // views drawing, and their screen
    QList<QObject *> m_holders;
    QHash<QString, int> m_frames;              // frames drawn per screen since the last figures()
    std::vector<uint64_t> m_figureGenerations; // each group's generation at the last figures()
    QElapsedTimer m_figureClock;
    Beat m_beat;
    QElapsedTimer m_beatClock;
    QTimer m_saveTimer;
    QThread m_thread;
};

} // namespace rinne
