#pragma once

#include "Layout.h"
#include "Runner.h"

#include <QList>
#include <QObject>
#include <QSize>
#include <QStringList>
#include <QThread>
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
    Q_PROPERTY(QString rule READ rule WRITE setRule NOTIFY ruleChanged)   // "B3/S23"; anything else is refused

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
    QString rule() const { return QString::fromStdString(m_rule.text()); }
    void setRule(const QString &text);

    // `by` drives the worlds (the add-on's shell object). When the last one holding them is gone (the add-on let go of),
    // every world stops and leaves its screens. A shell reload makes the new one before it destroys the old one.
    Q_INVOKABLE void hold(QObject *by);

    // Every world: a random soup over all of it, nothing at all, one generation.
    Q_INVOKABLE void soup(double density);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void step();

    Placement placement(const QString &screen) const;
    std::shared_ptr<const Snapshot> snapshot(int group) const;
    // The runner of a group, for the tests: one keeps its world as long as its group keeps its size.
    Runner *runner(int group) const;

signals:
    void screensChanged();
    void ownWorldChanged();
    void cellChanged();
    void playingChanged();
    void speedChanged();
    void trailChanged();
    void ruleChanged();
    // The worlds or what each screen shows of them changed: views look up their placement again.
    void layoutChanged();
    // A world has a new snapshot (a generation or an edit).
    void published(int group);
    // New worlds were made, empty (the first screens, or a layout that changed a world's size): time to fill them.
    void worldsMade();

private:
    void replan();
    void forEach(const std::function<void(World &)> &edit);

    QVariantList m_screens;
    QStringList m_ownWorld;
    int m_cell = 8;
    bool m_playing = false;
    int m_speed = 10;
    int m_trail = 0;
    Rule m_rule = Rule::conway();

    std::vector<ScreenRect> m_rects;
    LayoutPlan m_plan;
    std::vector<Runner *> m_runners;   // one per group of m_plan, living on m_thread
    QList<QObject *> m_holders;
    QThread m_thread;
};

} // namespace rinne
