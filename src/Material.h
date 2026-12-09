#pragma once

#include <QByteArray>
#include <QRect>
#include <QSGGeometryNode>
#include <QSGMaterial>
#include <QSGTexture>
#include <utility>
#include <vector>

class QRhiTexture;

namespace rinne {

// One screen's cells as an R8 texture, one texel per cell holding its display byte. Written by rectangles, sent to the
// GPU at the next frame: only what changed travels.
class CellTexture : public QSGTexture {
public:
    CellTexture();
    ~CellTexture() override;

    // The texture is made again at this size at the next commit, and what was written before is dropped.
    void resize(QSize size);
    // `bytes` holds rect.width() * rect.height() bytes, row after row.
    void write(const QRect &rect, QByteArray bytes);

    qint64 comparisonKey() const override;
    QRhiTexture *rhiTexture() const override { return m_texture; }
    QSize textureSize() const override { return m_size; }
    bool hasAlphaChannel() const override { return false; }
    bool hasMipmaps() const override { return false; }
    void commitTextureOperations(QRhi *rhi, QRhiResourceUpdateBatch *resourceUpdates) override;

private:
    QSize m_size;
    QRhiTexture *m_texture = nullptr;
    bool m_remake = false;
    std::vector<std::pair<QRect, QByteArray>> m_writes;
};

// The shader's uniform block after its matrix (std140: the offsets are those of shaders/rinne.frag). Lengths are in the
// item's logical px; colours are premultiplied.
struct CellUniforms {
    float opacity = 1;
    float trail = 0;        // the world's trail length: a dead cell's byte runs from 1 to this
    float cell[2] = {8, 8};
    float gap[2] = {0, 0};
    float offset[2] = {0, 0};   // where the texture's first cell starts
    float cells[2] = {1, 1};    // the texture's size
    float pad[2] = {0, 0};
    float background[4] = {0, 0, 0, 1};
    float grid[4] = {0, 0, 0, 1};   // the gaps (the background when the grid is off)
    float alive[4] = {1, 1, 1, 1};
    float born[4] = {1, 1, 1, 1};
    float fading[4] = {1, 1, 1, 1};   // a cell that just died; older ones fade from it to the background
};
static_assert(sizeof(CellUniforms) == 128);

class CellMaterial : public QSGMaterial {
public:
    CellMaterial();
    QSGMaterialType *type() const override;
    QSGMaterialShader *createShader(QSGRendererInterface::RenderMode mode) const override;
    int compare(const QSGMaterial *other) const override;

    CellTexture *texture = nullptr;
    // Which cells show, one byte per cell (shaders/rinne.frag): 0 none, 1 shown, 2 .. 9 shown shifted (a tear). A 1 x 1
    // texture of 1 shows them all.
    CellTexture *mask = nullptr;
    CellUniforms uniforms;
};

// One quad over the item, its cells drawn by the shader; every cell shown until the mask says otherwise.
class CellNode : public QSGGeometryNode {
public:
    CellNode();
    CellTexture *texture() { return &m_texture; }
    CellTexture *mask() { return &m_mask; }
    CellMaterial *cellMaterial() { return &m_material; }
    void setRect(const QRectF &rect);
    // The mask back to every cell shown.
    void showAll();

private:
    QSGGeometry m_geometry;
    CellMaterial m_material;
    CellTexture m_texture;
    CellTexture m_mask;
};

} // namespace rinne
