#include "Runner.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QThread>
#include <QTimer>
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>

namespace rinne {

std::string worldToRle(const World &world, const Place &place)
{
    Pattern p = world.toPattern();
    p.name = "Rinne world";
    p.comments.push_back("generation " + std::to_string(world.generation()));
    if (place.cell > 0)
        p.comments.push_back("place " + std::to_string(place.x) + " " + std::to_string(place.y) + " "
            + std::to_string(place.cell));
    return writeRle(p);
}

bool worldFromRle(World &world, const std::string &text, const Place &place)
{
    Pattern p;
    if (!readPattern(text, p) || p.width == 0 || p.height == 0)
        return false;
    World read(p.width, p.height);
    read.setRule(world.rule());
    read.stamp(p, 0, 0);
    int dx = 0, dy = 0;
    for (const std::string &c : p.comments) {
        if (c.rfind("generation ", 0) == 0)
            read.setGeneration(std::strtoull(c.c_str() + 11, nullptr, 10));
        Place was;
        if (std::sscanf(c.c_str(), "place %d %d %d", &was.x, &was.y, &was.cell) == 3 && was.cell > 0
            && was.cell == place.cell) {
            dx = int(std::lround(double(was.x - place.x) / place.cell));
            dy = int(std::lround(double(was.y - place.y) / place.cell));
        }
    }
    world.copyFrom(read, dx, dy);
    return true;
}

bool addLife(World &world, const std::vector<Pattern> &patterns, const std::vector<QRect> &areas, uint64_t seed)
{
    if (patterns.empty())
        return false;
    std::mt19937_64 random(seed);
    const Pattern p = patterns[random() % patterns.size()].transformed(int(random() % 8));
    std::vector<QRect> fit;
    for (const QRect &a : areas)
        if (a.width() >= p.width && a.height() >= p.height)
            fit.push_back(a);
    if (fit.empty())
        return false;
    QRect best;
    int fewest = INT_MAX;
    for (int i = 0; i < 64 && fewest > 0; ++i) {
        const QRect &a = fit[random() % fit.size()];
        // the box: the pattern and 4 cells around it, as much of it as the area holds
        const int bw = std::min(a.width(), p.width + 8), bh = std::min(a.height(), p.height + 8);
        const QRect box(a.left() + int(random() % uint64_t(a.width() - bw + 1)),
            a.top() + int(random() % uint64_t(a.height() - bh + 1)), bw, bh);
        int live = 0;
        for (int y = box.top(); y <= box.bottom() && live < fewest; ++y)
            for (int x = box.left(); x <= box.right(); ++x)
                live += world.alive(x, y);
        if (live < fewest) {
            fewest = live;
            best = box;
        }
    }
    world.stamp(p, best.left() + (best.width() - p.width) / 2, best.top() + (best.height() - p.height) / 2,
        World::Stamp::Drop);
    return true;
}

std::vector<Pattern> lifeFor(const Rule &rule, uint64_t seed)
{
    if (rule.states == 2)
        return methuselahs();
    World patch(12, 12);
    patch.soup(0.35, seed);
    return {patch.toPattern()};
}

Pattern flower(uint64_t seed)
{
    std::mt19937_64 random(seed);
    const int n = 7 + int(random() % 6);
    Pattern p;
    p.width = p.height = n;
    p.cells.assign(size_t(n) * n, 0);
    for (int y = 0; y < (n + 1) / 2; ++y)
        for (int x = y; x < (n + 1) / 2; ++x)
            if (random() % 10 < 4)
                for (const auto &[a, b] : {std::pair(x, y), std::pair(y, x)})
                    for (const int cx : {a, n - 1 - a})
                        for (const int cy : {b, n - 1 - b})
                            p.cells[size_t(cy) * n + cx] = 1;
    return p;
}

QRect changedCells(const Snapshot &snapshot, const QRect &area, uint64_t since)
{
    const QRect inside = area & QRect(0, 0, snapshot.width, snapshot.height);
    if (inside.isEmpty())
        return {};
    QRect out;
    for (int ty = inside.top() / World::Tile; ty <= inside.bottom() / World::Tile; ++ty)
        for (int tx = inside.left() / World::Tile; tx <= inside.right() / World::Tile; ++tx)
            if (snapshot.tileVersion[size_t(ty) * snapshot.tilesX + tx] > since)
                out |= QRect(tx * World::Tile, ty * World::Tile, World::Tile, World::Tile);
    return out & inside;
}

Runner::Runner(int width, int height, QThread *thread)
    : m_world(width, height)
    , m_timer(new QTimer(this))
{
    m_timer->setInterval(100);
    connect(m_timer, &QTimer::timeout, this, &Runner::tick);
    publish();   // before the move: nothing else touches the world yet
    moveToThread(thread);
}

void Runner::post(std::function<void(World &)> edit)
{
    QMetaObject::invokeMethod(this, [this, edit = std::move(edit)] {
        edit(m_world);
        settleAfterEdit();
        publish();
    }, Qt::QueuedConnection);
}

void Runner::setPlaying(bool on)
{
    QMetaObject::invokeMethod(this, [this, on] {
        if (on)
            m_timer->start();
        else
            m_timer->stop();
    }, Qt::QueuedConnection);
}

void Runner::setSpeed(int generationsPerSecond)
{
    QMetaObject::invokeMethod(this, [this, generationsPerSecond] {
        m_timer->setInterval(1000 / std::clamp(generationsPerSecond, 1, 60));
    }, Qt::QueuedConnection);
}

void Runner::stepOnce()
{
    QMetaObject::invokeMethod(this, &Runner::tick, Qt::QueuedConnection);
}

void Runner::save(const QString &path, const Place &place, bool wait)
{
    QMetaObject::invokeMethod(this, [this, path, place] {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QSaveFile f(path);
        const std::string text = worldToRle(m_world, place);
        if (f.open(QIODevice::WriteOnly)) {
            f.write(text.data(), qint64(text.size()));
            f.commit();
        }
    }, wait && thread() != QThread::currentThread() ? Qt::BlockingQueuedConnection : Qt::QueuedConnection);
}

void Runner::load(const QString &path, const Place &place)
{
    QMetaObject::invokeMethod(this, [this, path, place] {
        QFile f(path);
        const bool ok = f.open(QIODevice::ReadOnly) && worldFromRle(m_world, f.readAll().toStdString(), place);
        if (ok) {
            settleAfterEdit();
            publish();
        }
        emit loaded(ok);
    }, Qt::QueuedConnection);
}

void Runner::tick()
{
    QElapsedTimer t;
    t.start();
    m_world.step();
    m_stepMs = double(t.nsecsElapsed()) / 1e6;
    m_settle.feed(m_world.generation(), m_world.hash());
    m_visibleSettle.feed(m_world.generation(), m_world.visibleHash());
    publish();
}

void Runner::settleAfterEdit()
{
    m_settle.reset();
    m_visibleSettle.reset();
}

// A snapshot nobody holds any more (only the pool) is written again; the pool grows only while readers hold them all.
void Runner::publish()
{
    std::shared_ptr<Snapshot> s;
    for (const auto &p : m_pool) {
        if (p.use_count() == 1) {
            s = p;
            break;
        }
    }
    if (!s) {
        s = std::make_shared<Snapshot>();
        m_pool.push_back(s);
    }
    s->version = m_world.version();
    s->generation = m_world.generation();
    s->width = m_world.width();
    s->height = m_world.height();
    s->tilesX = m_world.tilesX();
    s->rule = m_world.rule();
    s->display.assign(m_world.display(), m_world.display() + size_t(s->width) * s->height);
    s->tileVersion = m_world.tileVersions();
    s->population = m_world.population();
    s->past = m_world.past();
    s->period = m_settle.period();
    s->visiblePeriod = m_visibleSettle.period();
    s->stepMs = m_stepMs;
    m_latest.store(s);
    emit published(s->version);
}

} // namespace rinne
