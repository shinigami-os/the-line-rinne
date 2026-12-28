#include "Rinne.h"

#include "Font.h"

#include <QDir>
#include <QFile>
#include <QRandomGenerator>
#include <algorithm>
#include <climits>
#include <cmath>

namespace rinne {

namespace {

constexpr uint64_t NotSettled = UINT64_MAX;

// What a world made empty waits for (Rinne::m_toFill).
enum Fill : uint8_t {
    FillNone,
    FillStart,   // as `start` says (the shell starting)
    FillNew,     // a soup, or nothing with `start` "empty" (its cell size changed: what was saved does not fit)
};

} // namespace

Rinne::Rinne(QObject *parent)
    : QObject(parent)
{
    m_thread.setObjectName(QStringLiteral("rinne"));
    m_thread.start();
    m_saveTimer.setInterval(10 * 60 * 1000);
    connect(&m_saveTimer, &QTimer::timeout, this, &Rinne::save);
}

// The last save waits for the worker, which ends right after. The runners are deleted on their thread as it finishes
// (deleteLater, then the thread runs its last deferred deletes).
Rinne::~Rinne()
{
    if (!m_stateDir.isEmpty())
        for (size_t i = 0; i < m_runners.size(); ++i)
            if (m_toFill[i] == FillNone)
                m_runners[i]->save(fileOf(int(i)), placeOf(int(i)), true);
    for (Runner *r : m_runners)
        r->deleteLater();
    m_thread.quit();
    m_thread.wait();
}

void Rinne::setScreens(const QVariantList &screens)
{
    if (screens == m_screens)
        return;
    m_screens = screens;
    replan();
    emit screensChanged();
}

void Rinne::setOwnWorld(const QStringList &names)
{
    if (names == m_ownWorld)
        return;
    m_ownWorld = names;
    replan();
    emit ownWorldChanged();
}

void Rinne::setCell(int cell)
{
    cell = std::clamp(cell, 4, 32);
    if (cell == m_cell)
        return;
    m_cell = cell;
    replan();
    emit cellChanged();
}

void Rinne::setPlaying(bool on)
{
    if (on == m_playing)
        return;
    m_playing = on;
    updateRunning();
    if (on) {
        m_saveTimer.start();
    } else {
        m_saveTimer.stop();
        save();
    }
    emit playingChanged();
}

void Rinne::setSpeed(int generationsPerSecond)
{
    generationsPerSecond = std::clamp(generationsPerSecond, 1, 60);
    if (generationsPerSecond == m_speed)
        return;
    m_speed = generationsPerSecond;
    for (Runner *r : m_runners)
        r->setSpeed(m_speed);
    emit speedChanged();
}

void Rinne::setTrail(int generations)
{
    generations = std::clamp(generations, 0, World::TrailMax);
    if (generations == m_trail)
        return;
    m_trail = generations;
    forEach([generations](World &w) { w.setTrail(generations); });
    emit trailChanged();
}

void Rinne::setRule(const QString &text)
{
    Rule rule;
    if (!Rule::parse(text.toStdString(), rule) || rule == m_rule)
        return;
    m_rule = rule;
    forEach([rule](World &w) { w.setRule(rule); });
    emit ruleChanged();
}

void Rinne::setEditing(bool on)
{
    if (on == m_editing)
        return;
    m_editing = on;
    forEach(keepPast());
    emit editingChanged();
}

// Half a minute at 10 generations a second, 4 MB at most: the editor is opened on what was just seen. While it is open,
// 5 minutes and 32 MB.
std::function<void(World &)> Rinne::keepPast() const
{
    return [editing = m_editing](World &w) {
        w.setPast(editing ? size_t(8) << 20 : size_t(1) << 20, editing ? 3000 : 300);
    };
}

void Rinne::hold(QObject *by)
{
    if (!by || m_holders.contains(by))
        return;
    m_holders.append(by);
    connect(by, &QObject::destroyed, this, [this, by] {
        m_holders.removeAll(by);
        if (m_holders.isEmpty()) {
            setPlaying(false);
            setScreens({});
        }
    });
}

void Rinne::soup(double density)
{
    for (Runner *r : m_runners) {
        const uint64_t seed = QRandomGenerator::global()->generate64();
        r->post([density, seed](World &w) { w.soup(density, seed); });
    }
}

void Rinne::clear()
{
    forEach([](World &w) { w.clear(); });
}

void Rinne::step()
{
    for (Runner *r : m_runners)
        r->stepOnce();
}

void Rinne::save()
{
    if (m_stateDir.isEmpty())
        return;
    for (size_t i = 0; i < m_runners.size(); ++i)
        if (m_toFill[i] == FillNone)
            m_runners[i]->save(fileOf(int(i)), placeOf(int(i)));
}

QStringList Rinne::screensOf(int group) const
{
    QStringList out;
    for (const ViewPlan &v : m_plan.views)
        if (v.group == group)
            out.append(QString::fromStdString(v.screen));
    return out;
}

QPoint Rinne::cellAt(const QString &screen, qreal x, qreal y) const
{
    const ViewPlan v = placement(screen).view;
    return QPoint(int(std::floor((x - v.offsetX) / m_planCell)), int(std::floor((y - v.offsetY) / m_planCell)));
}

QPointF Rinne::pointOf(const QString &screen, int x, int y) const
{
    const ViewPlan v = placement(screen).view;
    return QPointF(v.offsetX + x * m_planCell, v.offsetY + y * m_planCell);
}

bool Rinne::aliveAt(const QString &screen, int x, int y) const
{
    const Placement where = placement(screen);
    const std::shared_ptr<const Snapshot> s = snapshot(where.group);
    if (!s)
        return false;
    const int wx = ((where.view.cellX + x) % s->width + s->width) % s->width;
    const int wy = ((where.view.cellY + y) % s->height + s->height) % s->height;
    return s->display[size_t(wy) * s->width + wx] >= World::Born;
}

void Rinne::beginEdit(const QString &screen)
{
    if (Runner *r = runner(groupOf(screen)))
        r->post([](World &w) { w.beginEdit(); });
}

void Rinne::endEdit(const QString &screen)
{
    if (Runner *r = runner(groupOf(screen)))
        r->post([](World &w) { w.endEdit(); });
}

void Rinne::stroke(const QString &screen, int x0, int y0, int x1, int y1, bool on)
{
    const Placement where = placement(screen);
    if (Runner *r = runner(where.group)) {
        const int dx = where.view.cellX, dy = where.view.cellY;
        r->post([=](World &w) { w.stroke(x0 + dx, y0 + dy, x1 + dx, y1 + dy, on); });
    }
}

bool Rinne::stamp(const QString &pattern, const QString &screen, int x, int y, int symmetry, bool overwrite)
{
    return stampAs(overwrite ? World::Stamp::Overwrite : World::Stamp::Add, pattern, screen, x, y, symmetry);
}

bool Rinne::drop(const QString &pattern, const QString &screen, int x, int y, int symmetry)
{
    return stampAs(World::Stamp::Drop, pattern, screen, x, y, symmetry);
}

bool Rinne::stampAs(World::Stamp mode, const QString &pattern, const QString &screen, int x, int y, int symmetry)
{
    const Placement where = placement(screen);
    Pattern p;
    if (where.group < 0 || !readPattern(pattern.toStdString(), p))
        return false;
    p = p.transformed(std::clamp(symmetry, 0, 7));
    const int wx = where.view.cellX + x, wy = where.view.cellY + y;
    m_runners[size_t(where.group)]->post([p, wx, wy, mode](World &w) { w.stamp(p, wx, wy, mode); });
    return true;
}

void Rinne::undo(const QString &screen)
{
    if (Runner *r = runner(groupOf(screen)))
        r->post([](World &w) { w.undo(); });
}

void Rinne::redo(const QString &screen)
{
    if (Runner *r = runner(groupOf(screen)))
        r->post([](World &w) { w.redo(); });
}

void Rinne::stepWorld(const QString &screen)
{
    if (Runner *r = runner(groupOf(screen)))
        r->stepOnce();
}

void Rinne::back(const QString &screen, int generations)
{
    if (Runner *r = runner(groupOf(screen))) {
        r->post([generations](World &w) {
            for (int i = 0; i < generations && w.back(); ++i) { }
        });
    }
}

int Rinne::past(const QString &screen) const
{
    const std::shared_ptr<const Snapshot> s = snapshot(groupOf(screen));
    return s ? s->past : 0;
}

QString Rinne::copy(const QString &screen, int x, int y, int width, int height) const
{
    const Placement where = placement(screen);
    const std::shared_ptr<const Snapshot> s = snapshot(where.group);
    if (!s)
        return {};
    Pattern p;
    p.width = std::clamp(width, 0, s->width);
    p.height = std::clamp(height, 0, s->height);
    p.cells.assign(size_t(p.width) * p.height, 0);
    for (int py = 0; py < p.height; ++py) {
        const int wy = ((where.view.cellY + y + py) % s->height + s->height) % s->height;
        for (int px = 0; px < p.width; ++px) {
            const int wx = ((where.view.cellX + x + px) % s->width + s->width) % s->width;
            p.cells[size_t(py) * p.width + px] = patternCell(*s, size_t(wy) * s->width + wx);
        }
    }
    p = p.trimmed();
    p.rule = s->rule.text();
    return p.width == 0 ? QString() : QString::fromStdString(writeRle(p));
}

void Rinne::soupAt(const QString &screen, int x, int y, int width, int height)
{
    const Placement where = placement(screen);
    if (Runner *r = runner(where.group)) {
        const uint64_t seed = QRandomGenerator::global()->generate64();
        const double density = m_density;
        const int wx = where.view.cellX + x, wy = where.view.cellY + y;
        r->post([=](World &w) { w.soup(density, seed, wx, wy, width, height); });
    }
}

void Rinne::clearWorld(const QString &screen)
{
    if (Runner *r = runner(groupOf(screen)))
        r->post([](World &w) { w.clear(); });
}

// On the screens of the world that draw (all of its screens when none does).
void Rinne::addLife(int group)
{
    if (group < 0 || group >= int(m_runners.size()))
        return;
    std::vector<QRect> drawing, all;
    for (const ViewPlan &v : m_plan.views) {
        if (v.group != group)
            continue;
        const QRect area(v.cellX, v.cellY, v.cols, v.rows);
        all.push_back(area);
        if (std::find(m_drawing.cbegin(), m_drawing.cend(), QString::fromStdString(v.screen)) != m_drawing.cend())
            drawing.push_back(area);
    }
    const uint64_t seed = QRandomGenerator::global()->generate64();
    m_runners[size_t(group)]->post([areas = drawing.empty() ? all : drawing, seed](World &w) {
        rinne::addLife(w, lifeFor(w.rule(), seed), areas, seed);
    });
}

void Rinne::hear(const QList<qreal> &bars)
{
    if (!m_beatClock.isValid())
        m_beatClock.start();
    if (!m_beat.hear(bars.constData(), int(bars.size()), m_beatClock.elapsed()) || m_drawing.isEmpty())
        return;
    QRandomGenerator *random = QRandomGenerator::global();
    const Placement where = placement(m_drawing.values().at(random->bounded(int(m_drawing.size()))));
    if (!running(where.group))
        return;
    const Pattern p = flower(random->generate64());
    const int x = where.view.cellX + random->bounded(std::max(1, where.view.cols - p.width));
    const int y = where.view.cellY + random->bounded(std::max(1, where.view.rows - p.height));
    m_runners[size_t(where.group)]->post([p, x, y](World &w) { w.stamp(p, x, y, World::Stamp::Drop); });
}

void Rinne::setViewDrawing(const QObject *view, const QString &screen, bool on)
{
    if (on && !screen.isEmpty())
        m_drawing.insert(view, screen);
    else
        m_drawing.remove(view);
    updateRunning();
}

void Rinne::updateRunning()
{
    for (size_t i = 0; i < m_runners.size(); ++i) {
        bool watched = false;
        for (const QString &screen : std::as_const(m_drawing))
            watched = watched || placement(screen).group == int(i);
        const bool run = m_playing && watched;
        if (run != m_running[i]) {
            m_running[i] = run;
            m_runners[i]->setPlaying(run);
        }
    }
}

// A world that repeats (all of it, or what the screens show) for settledDelay seconds of running, counted in its own
// generations, gets a methuselah.
void Rinne::settle(int group)
{
    const std::shared_ptr<const Snapshot> s = snapshot(group);
    if (!s)
        return;
    uint64_t &since = m_settledSince[size_t(group)];
    if (s->period == 0 && s->visiblePeriod == 0) {
        since = NotSettled;
        return;
    }
    if (since == NotSettled || s->generation < since) {
        since = s->generation;
        return;
    }
    if (m_settled == QLatin1String("add")
        && s->generation - since >= uint64_t(std::max(1, m_settledDelay)) * uint64_t(m_speed)) {
        since = NotSettled;
        addLife(group);
    }
}

void Rinne::forEach(const std::function<void(World &)> &edit)
{
    for (Runner *r : m_runners)
        r->post(edit);
}

// linked.rle for the linked screens' world, <screen>.rle for a screen with a world of its own.
QString Rinne::fileOf(int group) const
{
    const GroupPlan &g = m_plan.groups[size_t(group)];
    const bool own = g.screens.size() == 1 && m_ownWorld.contains(QString::fromStdString(g.screens[0]));
    return m_stateDir + QLatin1Char('/') + (own ? QString::fromStdString(g.screens[0]) : QStringLiteral("linked"))
        + QStringLiteral(".rle");
}

Place Rinne::placeOf(int group) const
{
    const GroupPlan &g = m_plan.groups[size_t(group)];
    return {g.x, g.y, m_planCell};
}

Placement Rinne::placement(const QString &screen) const
{
    const std::string name = screen.toStdString();
    Placement p;
    for (const ViewPlan &v : m_plan.views) {
        if (v.screen == name) {
            p.group = v.group;
            p.view = v;
        }
    }
    for (const ScreenRect &r : m_rects)
        if (r.name == name)
            p.screen = QSize(r.width, r.height);
    return p;
}

QVariantList Rinne::figures()
{
    const double seconds = m_figureClock.isValid() ? std::max(0.001, double(m_figureClock.restart()) / 1000) : 0;
    if (!m_figureClock.isValid())
        m_figureClock.start();
    m_figureGenerations.resize(m_runners.size(), 0);
    QVariantList out;
    for (size_t g = 0; g < m_runners.size(); ++g) {
        const std::shared_ptr<const Snapshot> s = snapshot(int(g));
        const uint64_t generation = s ? s->generation : 0;
        const uint64_t before = m_figureGenerations[g];
        m_figureGenerations[g] = generation;
        const QStringList screens = screensOf(int(g));
        QVariantMap fps;
        for (const QString &screen : screens)
            fps.insert(screen, seconds > 0 ? m_frames.value(screen) / seconds : 0.0);
        out.append(QVariantMap {{QStringLiteral("screens"), screens},
            {QStringLiteral("generation"), qulonglong(generation)},
            {QStringLiteral("population"), s ? s->population : 0},
            {QStringLiteral("generationsPerSecond"), seconds > 0 && generation >= before ? double(generation - before) / seconds : 0.0},
            {QStringLiteral("stepMs"), s ? s->stepMs : 0.0},
            {QStringLiteral("running"), running(int(g))},
            {QStringLiteral("framesPerSecond"), fps}});
    }
    m_frames.clear();
    return out;
}

QSize Rinne::worldSize(const QString &screen) const
{
    const int group = placement(screen).group;
    if (group < 0 || group >= int(m_plan.groups.size()))
        return {};
    return QSize(m_plan.groups[size_t(group)].width, m_plan.groups[size_t(group)].height);
}

QVariantList Rinne::viewsOf(const QString &screen) const
{
    const Placement here = placement(screen);
    if (here.group < 0)
        return {};
    auto rect = [&here](const QString &name, int x, int y, int width, int height) {
        return QVariantMap {{QStringLiteral("screen"), name}, {QStringLiteral("x"), x - here.view.cellX},
            {QStringLiteral("y"), y - here.view.cellY}, {QStringLiteral("width"), width}, {QStringLiteral("height"), height}};
    };
    const QSize world = worldSize(screen);
    QVariantList out {rect(QString(), 0, 0, world.width(), world.height())};
    for (const ViewPlan &v : m_plan.views)
        if (v.group == here.group)
            out.append(rect(QString::fromStdString(v.screen), v.cellX, v.cellY, v.cols, v.rows));
    return out;
}

std::shared_ptr<const Snapshot> Rinne::snapshot(int group) const
{
    return group >= 0 && group < int(m_runners.size()) ? m_runners[size_t(group)]->latest() : nullptr;
}

Runner *Rinne::runner(int group) const
{
    return group >= 0 && group < int(m_runners.size()) ? m_runners[size_t(group)] : nullptr;
}

bool Rinne::running(int group) const
{
    return group >= 0 && group < int(m_running.size()) && m_running[size_t(group)];
}

// A group that keeps its size keeps its world. Otherwise the worlds are made again: once the first ones are filled,
// with the old cells where they were on the screens (same cell size), else empty, to be filled (fill()).
void Rinne::replan()
{
    std::vector<ScreenRect> rects;
    for (const QVariant &v : std::as_const(m_screens)) {
        const QVariantMap m = v.toMap();
        rects.push_back({m.value(QStringLiteral("name")).toString().toStdString(), m.value(QStringLiteral("x")).toInt(),
            m.value(QStringLiteral("y")).toInt(), m.value(QStringLiteral("width")).toInt(),
            m.value(QStringLiteral("height")).toInt()});
    }
    std::vector<std::string> own;
    for (const QString &name : std::as_const(m_ownWorld))
        own.push_back(name.toStdString());
    LayoutPlan plan = planLayout(rects, m_cell, own);

    const bool same = m_planCell == m_cell && plan.groups.size() == m_plan.groups.size()
        && std::equal(plan.groups.begin(), plan.groups.end(), m_plan.groups.begin(),
            [](const GroupPlan &a, const GroupPlan &b) { return a.width == b.width && a.height == b.height; });
    if (!same) {
        save();
        const bool carry = m_filledOnce && m_planCell == m_cell;
        std::vector<std::shared_ptr<const Snapshot>> old;
        for (Runner *r : m_runners) {
            old.push_back(r->latest());
            r->deleteLater();
        }
        const std::vector<GroupPlan> oldGroups = m_plan.groups;
        m_runners.clear();
        m_running.assign(plan.groups.size(), false);
        m_toFill.assign(plan.groups.size(), FillNone);
        m_settledSince.assign(plan.groups.size(), NotSettled);
        for (size_t i = 0; i < plan.groups.size(); ++i) {
            const GroupPlan &g = plan.groups[i];
            auto *r = new Runner(g.width, g.height, &m_thread);
            const Rule rule = m_rule;
            const int trail = m_trail;
            r->post([rule, trail](World &w) {
                w.setRule(rule);
                w.setTrail(trail);
            });
            r->post(keepPast());
            r->setSpeed(m_speed);
            connect(r, &Runner::published, this, [this, group = int(i)] {
                if (group < int(m_runners.size()))
                    settle(group);
                emit published(group);
            });
            m_runners.push_back(r);
            if (!carry) {
                m_toFill[i] = m_filledOnce ? FillNew : FillStart;
                continue;
            }
            // the old worlds' cells, moved to where they were on the screens
            Pattern cells;
            cells.width = g.width;
            cells.height = g.height;
            cells.cells.assign(size_t(g.width) * g.height, 0);
            uint64_t generation = 0;
            for (size_t o = 0; o < old.size(); ++o) {
                const Snapshot &s = *old[o];
                const int dx = int(std::lround(double(oldGroups[o].x - g.x) / m_cell));
                const int dy = int(std::lround(double(oldGroups[o].y - g.y) / m_cell));
                for (int y = 0; y < s.height; ++y) {
                    const int ny = y + dy;
                    if (ny < 0 || ny >= g.height)
                        continue;
                    for (int x = 0; x < s.width; ++x) {
                        const int nx = x + dx;
                        const uint8_t cell = patternCell(s, size_t(y) * s.width + x);
                        if (nx >= 0 && nx < g.width && cell)
                            cells.cells[size_t(ny) * g.width + nx] = cell;
                    }
                }
                generation = std::max(generation, s.generation);
            }
            r->post([cells = std::move(cells), generation](World &w) {
                World read(cells.width, cells.height);
                read.setRule(w.rule());
                read.stamp(cells, 0, 0);
                read.setGeneration(generation);
                w.copyFrom(read, 0, 0);
            });
        }
    }
    for (size_t i = 0; i < m_runners.size(); ++i)
        m_runners[i]->post([visible = plan.groups[i].visibleTiles](World &w) { w.setVisibleTiles(visible); });

    m_rects = std::move(rects);
    m_plan = std::move(plan);
    m_planCell = m_cell;
    emit layoutChanged();
    updateRunning();
    // once every binding has set its value: the screens may come before the start setting or the folder
    if (std::find(m_toFill.begin(), m_toFill.end(), FillStart) != m_toFill.end()
        || std::find(m_toFill.begin(), m_toFill.end(), FillNew) != m_toFill.end())
        QTimer::singleShot(0, this, &Rinne::fill);
}

void Rinne::fill()
{
    const bool nothingSaved = m_stateDir.isEmpty()
        || QDir(m_stateDir).entryList({QStringLiteral("*.rle")}, QDir::Files).isEmpty();
    const int primaryGroup = placement(m_primaryScreen).group;
    for (size_t i = 0; i < m_runners.size(); ++i) {
        const Fill how = Fill(m_toFill[i]);
        if (how == FillNone)
            continue;
        m_toFill[i] = FillNone;
        m_filledOnce = true;
        Runner *r = m_runners[i];
        const uint64_t seed = QRandomGenerator::global()->generate64();
        const double density = m_density;
        auto soupIt = [r, seed, density] { r->post([seed, density](World &w) { w.soup(density, seed); }); };
        if (m_start == QLatin1String("empty"))
            continue;
        if (how == FillNew || m_start != QLatin1String("last")) {
            soupIt();
            continue;
        }
        const QString file = m_stateDir.isEmpty() ? QString() : fileOf(int(i));
        if (!file.isEmpty() && QFile::exists(file)) {
            connect(r, &Runner::loaded, this, [soupIt](bool ok) {
                if (!ok)
                    soupIt();
            }, Qt::SingleShotConnection);
            r->load(file, placeOf(int(i)));
            continue;
        }
        // the very first world: "Kira Linux" burning, in the middle of the primary screen (or the first screen)
        const bool here = primaryGroup == int(i) || (primaryGroup < 0 && i == 0);
        if (!nothingSaved || !here) {
            soupIt();
            continue;
        }
        ViewPlan v;
        for (const ViewPlan &candidate : m_plan.views)
            if (candidate.group == int(i) && (v.cols == 0 || candidate.screen == m_primaryScreen.toStdString()))
                v = candidate;
        const int wide = textPattern("Kira Linux", TextStyle::Burning).width;
        const Pattern text = textPattern("Kira Linux", TextStyle::Burning, std::max(1, v.cols / 2 / std::max(1, wide)));
        const int x = v.cellX + (v.cols - text.width) / 2, y = v.cellY + (v.rows - text.height) / 2;
        r->post([text, x, y](World &w) { w.stamp(text, x, y, World::Stamp::Add); });
    }
}

} // namespace rinne
