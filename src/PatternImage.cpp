#include "PatternImage.h"

#include "Material.h"
#include "World.h"

#include <QQuickWindow>
#include <algorithm>
#include <cmath>

namespace rinne {

PatternImage::PatternImage(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
    connect(this, &PatternImage::lookChanged, this, &QQuickItem::update);
    connect(this, &QQuickItem::widthChanged, this, &QQuickItem::update);
    connect(this, &QQuickItem::heightChanged, this, &QQuickItem::update);
}

void PatternImage::setPattern(const QString &text)
{
    if (text == m_text)
        return;
    m_text = text;
    parse();
}

void PatternImage::setSymmetry(int symmetry)
{
    symmetry = std::clamp(symmetry, 0, 7);
    if (symmetry == m_symmetry)
        return;
    m_symmetry = symmetry;
    parse();
}

void PatternImage::parse()
{
    Pattern p;
    m_cells = readPattern(m_text.toStdString(), p) ? p.transformed(m_symmetry) : Pattern {};
    m_stages = m_cells.cells.empty() ? 0 : std::max(0, *std::max_element(m_cells.cells.begin(), m_cells.cells.end()) - 1);
    m_fresh = true;
    update();
    emit patternChanged();
}

QSGNode *PatternImage::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    auto *node = static_cast<CellNode *>(old);
    if (m_cells.width == 0 || m_cells.height == 0 || width() <= 0 || height() <= 0) {
        delete node;
        return nullptr;
    }
    if (!node) {
        node = new CellNode;
        node->cellMaterial()->setFlag(QSGMaterial::Blending);   // the cells only: the rest shows what is under
        m_fresh = true;
    }
    if (m_fresh) {
        QByteArray bytes(qsizetype(m_cells.cells.size()), Qt::Uninitialized);
        for (size_t i = 0; i < m_cells.cells.size(); ++i)
            bytes[qsizetype(i)] = char(m_cells.cells[i] == 1 ? World::Alive : std::max(0, m_cells.cells[i] - 1));
        node->texture()->resize(QSize(m_cells.width, m_cells.height));
        node->texture()->write(QRect(0, 0, m_cells.width, m_cells.height), bytes);
        m_fresh = false;
    }
    const double fit = std::min(width() / m_cells.width, height() / m_cells.height);
    const double cell = m_cell > 0 ? m_cell : fit >= 1 ? std::floor(fit) : fit;
    const double dpr = window() ? window()->effectiveDevicePixelRatio() : 1.0;
    CellUniforms &u = node->cellMaterial()->uniforms;
    u.trail = float(m_stages);
    u.cell[0] = u.cell[1] = float(cell);
    u.gap[0] = u.gap[1] = float(cell >= 4 ? 1.0 / dpr : 0.0);
    u.offset[0] = float(std::round((width() - cell * m_cells.width) / 2));
    u.offset[1] = float(std::round((height() - cell * m_cells.height) / 2));
    u.cells[0] = float(m_cells.width);
    u.cells[1] = float(m_cells.height);
    const float a = float(m_color.alphaF());
    const float on[4] = {float(m_color.redF()) * a, float(m_color.greenF()) * a, float(m_color.blueF()) * a, a};
    std::fill(std::begin(u.background), std::end(u.background), 0.f);
    std::fill(std::begin(u.grid), std::end(u.grid), 0.f);
    std::transform(std::begin(on), std::end(on), std::begin(u.fading), [](float v) { return v * 0.5f; });
    std::copy(std::begin(on), std::end(on), std::begin(u.alive));
    std::copy(std::begin(on), std::end(on), std::begin(u.born));
    node->setRect(boundingRect());
    node->markDirty(QSGNode::DirtyMaterial);
    return node;
}

} // namespace rinne
