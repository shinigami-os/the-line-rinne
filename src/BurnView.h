#pragma once

#include "Burn.h"

#include <QColor>
#include <QElapsedTimer>
#include <QQuickItem>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include <memory>

namespace rinne {

// The idle corruption of one screen (PLAN.md 12.4), over its windows: a Burn world of the screen's own cells, drawn by
// the cells' shader: clear cells fully transparent, black ones black, live ones in `aliveColor`.
//   start()     runs it for `duration` seconds at `speed` generations a second: methuselahs land at once, then more and
//               more often, each where the screen is still the clearest; in the last 15 % the clear cells left close in
//               from the stains, a ring a generation, and at the end none is left: the screen is black, and holds.
//   rollBack()  plays every change backwards, the last first, in `rollBackMs` (any input).
//   reset()     drops it at once (the lock, reduced motion).
class BurnView : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(int cell MEMBER m_cell NOTIFY lookChanged)   // logical px
    Q_PROPERTY(int gap MEMBER m_gap NOTIFY lookChanged)     // device px between cells
    Q_PROPERTY(QColor aliveColor MEMBER m_alive NOTIFY lookChanged)
    Q_PROPERTY(double duration MEMBER m_duration NOTIFY settingsChanged)   // seconds
    Q_PROPERTY(int speed MEMBER m_speed NOTIFY settingsChanged)            // generations a second
    Q_PROPERTY(int rollBackMs MEMBER m_rollBackMs NOTIFY settingsChanged)
    Q_PROPERTY(bool active READ active NOTIFY stateChanged)   // something shows: running, held, or rolling back
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)  // "idle", "running", "held", "rolling"

public:
    explicit BurnView(QQuickItem *parent = nullptr);
    ~BurnView() override;

    bool active() const { return m_state != Idle; }
    QString state() const;

    Q_INVOKABLE void start();
    Q_INVOKABLE void rollBack();
    Q_INVOKABLE void reset();

signals:
    void lookChanged();
    void settingsChanged();
    void stateChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

private:
    enum State { Idle, Running, Held, Rolling };
    void setState(State s);
    void advance();
    void rewind();

    int m_cell = 8;
    int m_gap = 1;
    QColor m_alive = Qt::white;
    double m_duration = 30;
    int m_speed = 25;
    int m_rollBackMs = 800;

    State m_state = Idle;
    std::unique_ptr<Burn> m_burn;
    int m_landed = 0;
    int m_rewindPerFrame = 1;
    QElapsedTimer m_clock;
    QTimer m_ticks;
    QTimer m_frames;
    bool m_dirty = false;
    bool m_resized = false;
};

} // namespace rinne
