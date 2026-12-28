#include "RinneView.h"

#include "Material.h"

#include <QQmlEngine>
#include <QQuickWindow>
#include <algorithm>
#include <cstring>

namespace rinne {

namespace {

QByteArray copyCells(const Snapshot &s, const QRect &r)
{
    QByteArray out(qsizetype(r.width()) * r.height(), Qt::Uninitialized);
    for (int y = 0; y < r.height(); ++y)
        std::memcpy(out.data() + size_t(y) * r.width(), s.display.data() + size_t(r.top() + y) * s.width + r.left(),
            size_t(r.width()));
    return out;
}

void premultiplied(const QColor &c, float out[4])
{
    const float a = float(c.alphaF());
    out[0] = float(c.redF()) * a;
    out[1] = float(c.greenF()) * a;
    out[2] = float(c.blueF()) * a;
    out[3] = a;
}

} // namespace

RinneView::RinneView(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
    connect(this, &RinneView::lookChanged, this, &QQuickItem::update);
}

RinneView::~RinneView()
{
    if (m_rinne)
        m_rinne->setViewDrawing(this, {}, false);
}

// The worlds run only while some view of them draws.
void RinneView::report()
{
    if (m_rinne)
        m_rinne->setViewDrawing(this, m_screen, m_drawing);
}

void RinneView::setScreen(const QString &screen)
{
    if (screen == m_screen)
        return;
    m_screen = screen;
    if (isComponentComplete())
        place();
    emit screenChanged();
}

void RinneView::setDrawing(bool on)
{
    if (on == m_drawing)
        return;
    m_drawing = on;
    report();
    refresh();
    emit drawingChanged();
}

void RinneView::setZoom(qreal zoom)
{
    if (zoom == m_zoom)
        return;
    const bool other = (zoom > 0) != (m_zoom > 0);
    m_zoom = zoom;
    if (other)
        remake();
    emit lookChanged();
}

void RinneView::componentComplete()
{
    QQuickItem::componentComplete();
    if (QQmlEngine *engine = qmlEngine(this))
        m_rinne = engine->singletonInstance<Rinne *>("TheLine.Rinne", "Rinne");
    if (!m_rinne) {
        qWarning("rinne: a RinneView outside a QML engine shows nothing");
        return;
    }
    connect(m_rinne, &Rinne::layoutChanged, this, &RinneView::place);
    connect(m_rinne, &Rinne::published, this, [this](int group) {
        if (group == m_place.group)
            refresh();
    });
    connect(m_rinne, &Rinne::trailChanged, this, &QQuickItem::update);
    connect(m_rinne, &Rinne::ruleChanged, this, &QQuickItem::update);
    place();
}

void RinneView::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size())
        update();
}

QRect RinneView::area() const
{
    if (m_zoom > 0 && m_rinne)
        return QRect(QPoint(0, 0), m_rinne->worldSize(m_screen));
    return QRect(m_place.view.cellX, m_place.view.cellY, m_place.view.cols, m_place.view.rows);
}

// A new world, a new part of it, or a new screen: the whole texture is made again, and drawn once even while not
// drawing (the last frame would show the wrong cells; a still shows its first one).
void RinneView::place()
{
    m_place = m_rinne ? m_rinne->placement(m_screen) : Placement {};
    report();
    remake();
}

void RinneView::remake()
{
    m_remake = true;
    m_dirty = QRect();
    m_snapshot.reset();
    update();
}

void RinneView::refresh()
{
    if (!m_drawing || !m_rinne || m_place.group < 0)
        return;
    if (m_remake) {
        update();
        return;
    }
    std::shared_ptr<const Snapshot> s = m_rinne->snapshot(m_place.group);
    if (!s)
        return;
    const QRect changed = changedCells(*s, area(), m_since);
    m_since = s->version;
    if (changed.isEmpty())
        return;
    m_dirty |= changed;
    m_snapshot = std::move(s);
    update();
}

QSGNode *RinneView::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    auto *node = static_cast<CellNode *>(old);
    const QRect cells = area();
    std::shared_ptr<const Snapshot> latest;
    if (m_rinne && m_place.group >= 0 && (m_remake || !node))
        latest = m_rinne->snapshot(m_place.group);
    const bool remake = m_remake || !node;
    if (!m_rinne || m_place.group < 0 || cells.isEmpty() || m_place.screen.isEmpty() || width() <= 0 || height() <= 0
        || (remake && (!latest || !QRect(0, 0, latest->width, latest->height).contains(cells)))) {
        delete node;
        m_snapshot.reset();
        return nullptr;
    }
    if (!node)
        node = new CellNode;

    if (remake) {
        node->texture()->resize(cells.size());
        node->texture()->write(QRect(QPoint(0, 0), cells.size()), copyCells(*latest, cells));
        m_since = latest->version;
        m_remake = false;
        m_dirty = QRect();
        m_snapshot.reset();
    } else if (m_snapshot && !m_dirty.isEmpty()) {
        node->texture()->write(m_dirty.translated(-cells.topLeft()), copyCells(*m_snapshot, m_dirty));
        m_dirty = QRect();
        m_snapshot.reset();
    }

    m_rinne->frameDrawn(m_screen);

    // The item stands for the whole screen: lengths are the screen's, scaled to the item.
    const double sx = width() / m_place.screen.width(), sy = height() / m_place.screen.height();
    const double gap = std::max(m_gap, m_grid ? 1 : 0) / (window() ? window()->effectiveDevicePixelRatio() : 1.0);
    const double cell = m_zoom > 0 ? m_zoom : m_rinne->cell();
    // where the first cell of the texture is drawn
    const QPointF at = m_zoom > 0 ? m_origin - QPointF(m_place.view.cellX, m_place.view.cellY) * m_zoom
                                  : QPointF(m_place.view.offsetX, m_place.view.offsetY);
    CellUniforms &u = node->cellMaterial()->uniforms;
    u.trail = float(m_rinne->fade());
    u.cell[0] = float(cell * sx);
    u.cell[1] = float(cell * sy);
    u.gap[0] = float(gap * sx);
    u.gap[1] = float(gap * sy);
    u.offset[0] = float(at.x() * sx);
    u.offset[1] = float(at.y() * sy);
    u.cells[0] = float(cells.width());
    u.cells[1] = float(cells.height());
    premultiplied(m_background, u.background);
    premultiplied(m_grid ? m_gridColor : m_background, u.grid);
    premultiplied(m_alive, u.alive);
    premultiplied(m_born, u.born);
    premultiplied(m_trail, u.fading);
    node->setRect(boundingRect());
    node->markDirty(QSGNode::DirtyMaterial);
    return node;
}

} // namespace rinne
