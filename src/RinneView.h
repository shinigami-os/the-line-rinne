#pragma once

#include "Rinne.h"

#include <QColor>
#include <QPointer>
#include <QQuickItem>
#include <QRect>
#include <memory>

namespace rinne {

// One screen's part of a world, drawn as one textured quad that fills the item (the item stands for the whole screen:
// a smaller one, a preview, scales the cells down). It asks for a frame only when a cell it shows changed, and only while
// `drawing`; otherwise it keeps its last frame and catches up when it draws again. A view that has drawn nothing yet draws
// once anyway (a still: the lock's frozen world). Black and white unless told otherwise.
class RinneView : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString screen READ screen WRITE setScreen NOTIFY screenChanged)
    Q_PROPERTY(bool drawing READ drawing WRITE setDrawing NOTIFY drawingChanged)
    // The editor's zoom. 0: the screen's own part of the world, as the wallpaper shows it. More: the whole world, in cells
    // of `zoom` logical px, the screen's cell (0, 0) drawn at `origin` (item px).
    Q_PROPERTY(qreal zoom READ zoom WRITE setZoom NOTIFY lookChanged)
    Q_PROPERTY(QPointF origin MEMBER m_origin NOTIFY lookChanged)
    Q_PROPERTY(int gap MEMBER m_gap NOTIFY lookChanged)   // device px between cells, 0 .. 2
    Q_PROPERTY(bool grid MEMBER m_grid NOTIFY lookChanged)   // the gaps of every cell drawn in gridColor (1 px at least)
    Q_PROPERTY(QColor gridColor MEMBER m_gridColor NOTIFY lookChanged)
    Q_PROPERTY(QColor backgroundColor MEMBER m_background NOTIFY lookChanged)
    Q_PROPERTY(QColor aliveColor MEMBER m_alive NOTIFY lookChanged)
    Q_PROPERTY(QColor bornColor MEMBER m_born NOTIFY lookChanged)
    Q_PROPERTY(QColor trailColor MEMBER m_trail NOTIFY lookChanged)   // a cell that just died; older ones fade out

public:
    explicit RinneView(QQuickItem *parent = nullptr);
    ~RinneView() override;

    QString screen() const { return m_screen; }
    void setScreen(const QString &screen);
    bool drawing() const { return m_drawing; }
    void setDrawing(bool on);
    qreal zoom() const { return m_zoom; }
    void setZoom(qreal zoom);

signals:
    void screenChanged();
    void drawingChanged();
    void lookChanged();

protected:
    void componentComplete() override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

private:
    void place();
    void remake();
    void refresh();
    void report();
    QRect area() const;   // the world cells in the texture

    QString m_screen;
    bool m_drawing = true;
    qreal m_zoom = 0;
    QPointF m_origin;
    int m_gap = 1;
    bool m_grid = false;
    QColor m_gridColor = QColor(0x26, 0x26, 0x26);
    QColor m_background = QColor(0x00, 0x00, 0x00);
    QColor m_alive = QColor(0xFF, 0xFF, 0xFF);
    QColor m_born = QColor(0xFF, 0xFF, 0xFF);
    QColor m_trail = QColor(0x80, 0x80, 0x80);

    QPointer<Rinne> m_rinne;
    Placement m_place;
    // What waits for the next frame: the cells of m_dirty (world cells) from m_snapshot, or the whole texture again.
    std::shared_ptr<const Snapshot> m_snapshot;
    QRect m_dirty;
    bool m_remake = true;
    uint64_t m_since = 0;   // every cell shown is uploaded up to this world version
};

} // namespace rinne
