#include "Runner.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QThread>
#include <QTimer>
#include <algorithm>
#include <cstdlib>

namespace rinne {

std::string worldToRle(const World &world)
{
    Pattern p = world.toPattern();
    p.name = "Rinne world";
    p.comments.push_back("generation " + std::to_string(world.generation()));
    return writeRle(p);
}

bool worldFromRle(World &world, const std::string &text)
{
    Pattern p;
    if (!readPattern(text, p) || p.width == 0 || p.height == 0)
        return false;
    World read(p.width, p.height);
    read.stamp(p, 0, 0);
    for (const std::string &c : p.comments)
        if (c.rfind("generation ", 0) == 0)
            read.setGeneration(std::strtoull(c.c_str() + 11, nullptr, 10));
    world.copyFrom(read, 0, 0);
    return true;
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

void Runner::save(const QString &path)
{
    QMetaObject::invokeMethod(this, [this, path] {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QSaveFile f(path);
        const std::string text = worldToRle(m_world);
        if (f.open(QIODevice::WriteOnly)) {
            f.write(text.data(), qint64(text.size()));
            f.commit();
        }
    }, Qt::QueuedConnection);
}

void Runner::load(const QString &path)
{
    QMetaObject::invokeMethod(this, [this, path] {
        QFile f(path);
        const bool ok = f.open(QIODevice::ReadOnly) && worldFromRle(m_world, f.readAll().toStdString());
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
    s->display.assign(m_world.display(), m_world.display() + size_t(s->width) * s->height);
    s->tileVersion = m_world.tileVersions();
    s->population = m_world.population();
    s->period = m_settle.period();
    s->visiblePeriod = m_visibleSettle.period();
    s->stepMs = m_stepMs;
    m_latest.store(s);
    emit published(s->version);
}

} // namespace rinne
