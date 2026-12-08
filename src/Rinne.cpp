#include "Rinne.h"

#include <QRandomGenerator>
#include <algorithm>

namespace rinne {

Rinne::Rinne(QObject *parent)
    : QObject(parent)
{
    m_thread.setObjectName(QStringLiteral("rinne"));
    m_thread.start();
}

// The runners are deleted on their thread as it finishes (deleteLater, then the thread runs its last deferred deletes).
Rinne::~Rinne()
{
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
    for (Runner *r : m_runners)
        r->setPlaying(on);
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

void Rinne::forEach(const std::function<void(World &)> &edit)
{
    for (Runner *r : m_runners)
        r->post(edit);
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

std::shared_ptr<const Snapshot> Rinne::snapshot(int group) const
{
    return group >= 0 && group < int(m_runners.size()) ? m_runners[size_t(group)]->latest() : nullptr;
}

Runner *Rinne::runner(int group) const
{
    return group >= 0 && group < int(m_runners.size()) ? m_runners[size_t(group)] : nullptr;
}

// A group that keeps its size keeps its world. Any other change makes the worlds again, empty.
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

    const bool same = plan.groups.size() == m_plan.groups.size()
        && std::equal(plan.groups.begin(), plan.groups.end(), m_plan.groups.begin(),
            [](const GroupPlan &a, const GroupPlan &b) { return a.width == b.width && a.height == b.height; });
    if (!same) {
        for (Runner *r : m_runners)
            r->deleteLater();
        m_runners.clear();
        for (size_t i = 0; i < plan.groups.size(); ++i) {
            auto *r = new Runner(plan.groups[i].width, plan.groups[i].height, &m_thread);
            const Rule rule = m_rule;
            const int trail = m_trail;
            r->post([rule, trail](World &w) {
                w.setRule(rule);
                w.setTrail(trail);
            });
            r->setSpeed(m_speed);
            r->setPlaying(m_playing);
            connect(r, &Runner::published, this, [this, group = int(i)] { emit published(group); });
            m_runners.push_back(r);
        }
    }
    for (size_t i = 0; i < m_runners.size(); ++i)
        m_runners[i]->post([visible = plan.groups[i].visibleTiles](World &w) { w.setVisibleTiles(visible); });

    m_rects = std::move(rects);
    m_plan = std::move(plan);
    emit layoutChanged();
    if (!same && !m_runners.empty())
        emit worldsMade();
}

} // namespace rinne
