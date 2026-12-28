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
    Rule rule;               // with more than 2 states, the bytes under World::Born are cells dying, not a trail
    std::vector<uint8_t> display;
    std::vector<uint64_t> tileVersion;
    int population = 0;
    int past = 0;            // how many generations it can go back (World::past)
    int period = 0;          // the whole world repeats with this period (0: it does not, as far as is known)
    int visiblePeriod = 0;   // what the screens show of it repeats with this one
    double stepMs = 0;       // how long the last step took
};

// Cell i of a snapshot as a Pattern's: 0 empty, 1 alive, 2 .. dying.
inline uint8_t patternCell(const Snapshot &s, size_t i)
{
    const uint8_t byte = s.display[i];
    return byte >= World::Born ? 1 : s.rule.states > 2 && byte ? uint8_t(byte + 1) : uint8_t(0);
}

// Where a world lies on the screens: its top-left in the compositor's logical px, and its cell size (0: not known).
struct Place {
    int x = 0;
    int y = 0;
    int cell = 0;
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
    // The world written as RLE (with its generation and its place), atomically, and read back as worldFromRle reads it.
    // `wait`: return once it is written (the last save, as the shell ends). `loaded` says how a load went.
    void save(const QString &path, const Place &place, bool wait = false);
    void load(const QString &path, const Place &place);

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

// The world as an RLE text with its generation (and its place, when known), and back: the text replaces the world's
// cells. Saved with the same cell size, the cells land where they were on the screens (those that fall outside are
// dropped); otherwise at the top-left.
std::string worldToRle(const World &world, const Place &place = {});
bool worldFromRle(World &world, const std::string &text, const Place &place = {});

// Add life: one of `patterns`, turned and flipped at random, stamped into the emptiest of a few random boxes in `areas`
// (world cells), with 4 empty cells around it if it can. False when no area can hold it.
bool addLife(World &world, const std::vector<Pattern> &patterns, const std::vector<QRect> &areas, uint64_t seed);

// What Add life drops into a world of this rule: the methuselahs, which are Life's, or with dying states a small random
// soup.
std::vector<Pattern> lifeFor(const Rule &rule, uint64_t seed);

// What a beat drops into a world: a small random soup, the same on every side. It opens like a flower and is mostly over
// in 30 generations (a plain one churns for 200, and leaves four times as much behind).
Pattern flower(uint64_t seed);

} // namespace rinne
