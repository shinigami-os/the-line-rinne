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
// `masked`: only the cells set by setBlock() show (the idle corruption), the rest is fully transparent; a block can
// show the world a few cells away (`shift` 1 .. 8: the tears of shaders/rinne.frag). The mask is in the screen's cells,
// as the editor's (0, 0) is the first cell the screen shows, and it is cleared when the screen's cells change.
class RinneView : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString screen READ screen WRITE setScreen NOTIFY screenChanged)
    Q_PROPERTY(bool drawing READ drawing WRITE setDrawing NOTIFY drawingChanged)
    Q_PROPERTY(int gap MEMBER m_gap NOTIFY lookChanged)   // device px between cells, 0 .. 2
    Q_PROPERTY(bool grid MEMBER m_grid NOTIFY lookChanged)   // the gaps of every cell drawn in gridColor (1 px at least)
    Q_PROPERTY(QColor gridColor MEMBER m_gridColor NOTIFY lookChanged)
    Q_PROPERTY(QColor backgroundColor MEMBER m_background NOTIFY lookChanged)
    Q_PROPERTY(QColor aliveColor MEMBER m_alive NOTIFY lookChanged)
    Q_PROPERTY(QColor bornColor MEMBER m_born NOTIFY lookChanged)
    Q_PROPERTY(QColor trailColor MEMBER m_trail NOTIFY lookChanged)   // a cell that just died; older ones fade out
    Q_PROPERTY(bool masked READ masked WRITE setMasked NOTIFY maskedChanged)

public:
    explicit RinneView(QQuickItem *parent = nullptr);
    ~RinneView() override;

    QString screen() const { return m_screen; }
    void setScreen(const QString &screen);
    bool drawing() const { return m_drawing; }
    void setDrawing(bool on);
    bool masked() const { return m_masked; }
    void setMasked(bool on);

    // Shows (shift 0: the cells themselves; 1 .. 8: a tear) or hides (shift -1) a rectangle of the screen's cells.
    Q_INVOKABLE void setBlock(int x, int y, int width, int height, int shift);
    Q_INVOKABLE void clearMask();

signals:
    void screenChanged();
    void drawingChanged();
    void lookChanged();
    void maskedChanged();

protected:
    void componentComplete() override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

private:
    void place();
    void refresh();
    void report();
    QRect area() const;

    QString m_screen;
    bool m_drawing = true;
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

    bool m_masked = false;
    QByteArray m_mask;      // cols x rows of the screen's cells, the bytes of the shader's mask
    QRect m_maskDirty;      // what changed in it since the last frame (in the mask's own cells)
    bool m_maskRemake = false;
};

} // namespace rinne
