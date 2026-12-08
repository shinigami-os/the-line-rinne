#pragma once

#include "Settle.h"
#include "World.h"

#include <QObject>
#include <QRect>
#include <QString>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

class QThread;
class QTimer;

namespace rinne {

// One generation of a world as it was published, for the views: never changed once published, read by any thread.
struct Snapshot {
    uint64_t version = 0;
    uint64_t generation = 0;
    int width = 0;
    int height = 0;
    int tilesX = 0;
    std::vector<uint8_t> display;
    std::vector<uint64_t> tileVersion;
    int population = 0;
    int period = 0;          // the whole world repeats with this period (0: it does not, as far as is known)
    int visiblePeriod = 0;   // what the screens show of it repeats with this one
    double stepMs = 0;       // how long the last step took
};

// The cells of `area` (world cells) in tiles that changed after version `since`, as one rectangle inside `area`: what a
// view showing `area` uploads when it last uploaded at `since`. Empty when nothing it shows changed.
QRect changedCells(const Snapshot &snapshot, const QRect &area, uint64_t since);

// One world on a worker thread (several Runners can share one): its clock, the edits queued to it, and the latest
// snapshot. Made on any thread, then it lives on `thread`; destroy it with deleteLater(), before the thread ends.
// Every call below may come from any thread: the work is queued to the worker, which publishes when it is done.
class Runner : public QObject {
    Q_OBJECT

public:
    Runner(int width, int height, QThread *thread);

    // Runs `edit` on the worker, between two generations, then publishes. Any change but a step: a stroke, a stamp, the
    // rule, the trail, the visible tiles, a layout's copy...
    void post(std::function<void(World &)> edit);
    void setPlaying(bool on);
    void setSpeed(int generationsPerSecond);   // 1 .. 60
    void stepOnce();
    // The world written as RLE (with its generation), atomically, and read back: a world of another size keeps what
    // fits, from the top-left. `loaded` says how it went.
    void save(const QString &path);
    void load(const QString &path);

    std::shared_ptr<const Snapshot> latest() const { return m_latest.load(); }

signals:
    // Both emitted on the worker thread: connect them queued.
    void published(quint64 version);
    void loaded(bool ok);

private:
    void tick();
    void publish();
    void settleAfterEdit();

    // worker thread only, after construction
    World m_world;
    QTimer *m_timer;
    Settle m_settle;
    Settle m_visibleSettle;
    double m_stepMs = 0;
    std::vector<std::shared_ptr<Snapshot>> m_pool;

    std::atomic<std::shared_ptr<const Snapshot>> m_latest;
};

// The world as an RLE text with its generation, and back. Used by Runner::save and load, and by the tests.
std::string worldToRle(const World &world);
bool worldFromRle(World &world, const std::string &text);

} // namespace rinne
