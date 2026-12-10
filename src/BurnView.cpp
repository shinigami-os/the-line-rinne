#include "BurnView.h"

#include "Material.h"

#include <QQuickWindow>
#include <QRandomGenerator>
#include <algorithm>
#include <cmath>

namespace rinne {

namespace {

void premultiplied(const QColor &c, float out[4])
{
    const float a = float(c.alphaF());
    out[0] = float(c.redF()) * a;
    out[1] = float(c.greenF()) * a;
    out[2] = float(c.blueF()) * a;
    out[3] = a;
}

// How many patterns have landed by `t` (0 .. 1 of the run), for a screen of `cells` cells: a few at once, more and more.
int landedBy(double t, int cells)
{
    return int(std::lround(cells / 8000.0 * (1 + 12 * t * t)));
}

} // namespace

BurnView::BurnView(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
    connect(this, &BurnView::lookChanged, this, &QQuickItem::update);
    m_ticks.setTimerType(Qt::PreciseTimer);
    connect(&m_ticks, &QTimer::timeout, this, &BurnView::advance);
    m_frames.setInterval(16);
    connect(&m_frames, &QTimer::timeout, this, &BurnView::rewind);
}

BurnView::~BurnView() = default;

QString BurnView::state() const
{
    switch (m_state) {
    case Running:
        return QStringLiteral("running");
    case Held:
        return QStringLiteral("held");
    case Rolling:
        return QStringLiteral("rolling");
    case Idle:
        break;
    }
    return QStringLiteral("idle");
}

void BurnView::setState(State s)
{
    if (s == m_state)
        return;
    m_state = s;
    emit stateChanged();
}

void BurnView::start()
{
    const int cell = std::max(1, m_cell);
    const int cols = int(std::ceil(width() / cell)), rows = int(std::ceil(height() / cell));
    if (cols <= 0 || rows <= 0)
        return;
    m_frames.stop();
    m_burn = std::make_unique<Burn>(cols, rows, QRandomGenerator::global()->generate64());
    m_landed = 0;
    m_clock.start();
    m_ticks.start(std::max(1, 1000 / std::max(1, m_speed)));
    m_resized = true;
    setState(Running);
    advance();
}

void BurnView::advance()
{
    if (!m_burn)
        return;
    const double t = std::min(1.0, double(m_clock.elapsed()) / 1000 / std::max(1.0, m_duration));
    const int cells = m_burn->width() * m_burn->height();
    for (const int want = landedBy(t, cells); m_landed < want; ++m_landed)
        m_burn->landSomewhere(methuselahs());
    m_burn->step();
    if (t >= 1)
        m_burn->erode(true);
    else if (t > 0.85)
        m_burn->erode();
    m_burn->tick();
    m_dirty = true;
    update();
    if (t >= 1) {
        m_ticks.stop();
        setState(Held);
    }
}

void BurnView::rollBack()
{
    if (!m_burn || m_state == Idle || m_state == Rolling)
        return;
    m_ticks.stop();
    // every tick back within the time given, a frame at a time
    m_rewindPerFrame = std::max(1, int(std::ceil(m_burn->ticks() * 16.0 / std::max(16, m_rollBackMs))));
    setState(Rolling);
    m_frames.start();
}

void BurnView::rewind()
{
    if (!m_burn) {
        m_frames.stop();
        return;
    }
    bool more = true;
    for (int i = 0; i < m_rewindPerFrame && more; ++i)
        more = m_burn->back();
    m_dirty = true;
    update();
    if (!more)
        reset();
}

void BurnView::reset()
{
    m_ticks.stop();
    m_frames.stop();
    m_burn.reset();
    m_dirty = true;
    update();
    setState(Idle);
}

QSGNode *BurnView::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    auto *node = static_cast<CellNode *>(old);
    if (!m_burn || width() <= 0 || height() <= 0) {
        delete node;
        return nullptr;
    }
    if (!node) {
        node = new CellNode;
        node->cellMaterial()->setFlag(QSGMaterial::Blending, true);
        m_resized = true;
    }
    const QSize size(m_burn->width(), m_burn->height());
    if (m_resized) {
        node->texture()->resize(size);
        node->mask()->resize(size);
        m_resized = false;
        m_dirty = true;
    }
    if (m_dirty) {
        const std::vector<uint8_t> &cells = m_burn->cells();
        QByteArray states(qsizetype(cells.size()), Qt::Uninitialized), shown(qsizetype(cells.size()), Qt::Uninitialized);
        for (size_t i = 0; i < cells.size(); ++i) {
            states[qsizetype(i)] = char(cells[i] == Burn::Alive ? 129 : 0);
            shown[qsizetype(i)] = char(cells[i] == Burn::Clear ? 0 : 1);
        }
        node->texture()->write(QRect(QPoint(0, 0), size), states);
        node->mask()->write(QRect(QPoint(0, 0), size), shown);
        m_dirty = false;
    }

    const double gap = m_gap / (window() ? window()->effectiveDevicePixelRatio() : 1.0);
    CellUniforms &u = node->cellMaterial()->uniforms;
    u.trail = 0;
    u.cell[0] = u.cell[1] = float(std::max(1, m_cell));
    u.gap[0] = u.gap[1] = float(gap);
    u.offset[0] = u.offset[1] = 0;
    u.cells[0] = float(size.width());
    u.cells[1] = float(size.height());
    const QColor black(0, 0, 0);
    premultiplied(black, u.background);
    premultiplied(black, u.grid);
    premultiplied(m_alive, u.alive);
    premultiplied(m_alive, u.born);
    premultiplied(black, u.fading);
    node->setRect(boundingRect());
    node->markDirty(QSGNode::DirtyMaterial);
    return node;
}

} // namespace rinne
