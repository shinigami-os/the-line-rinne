#include "Material.h"

#include <QSGMaterialShader>
#include <QVarLengthArray>
#include <cstring>
#include <rhi/qrhi.h>

namespace rinne {

namespace {

class CellShader : public QSGMaterialShader {
public:
    CellShader()
    {
        setShaderFileName(VertexStage, QStringLiteral(":/TheLine/Rinne/shaders/rinne.vert.qsb"));
        setShaderFileName(FragmentStage, QStringLiteral(":/TheLine/Rinne/shaders/rinne.frag.qsb"));
    }

    bool updateUniformData(RenderState &state, QSGMaterial *newMaterial, QSGMaterial *) override
    {
        QByteArray *buffer = state.uniformData();
        CellUniforms u = static_cast<CellMaterial *>(newMaterial)->uniforms;
        u.opacity = state.opacity();
        if (buffer->size() < 64 + int(sizeof u))
            return false;
        std::memcpy(buffer->data(), state.combinedMatrix().constData(), 64);
        std::memcpy(buffer->data() + 64, &u, sizeof u);
        return true;
    }

    // binding 1: the cells; binding 2: the mask
    void updateSampledImage(RenderState &state, int binding, QSGTexture **texture, QSGMaterial *newMaterial,
        QSGMaterial *) override
    {
        auto *m = static_cast<CellMaterial *>(newMaterial);
        CellTexture *t = binding == 2 ? m->mask : m->texture;
        t->commitTextureOperations(state.rhi(), state.resourceUpdateBatch());
        *texture = t;
    }
};

} // namespace

CellTexture::CellTexture()
{
    setFiltering(Nearest);
    setMipmapFiltering(None);
    setHorizontalWrapMode(ClampToEdge);
    setVerticalWrapMode(ClampToEdge);
}

CellTexture::~CellTexture()
{
    if (m_texture)
        m_texture->deleteLater();
}

void CellTexture::resize(QSize size)
{
    m_size = size;
    m_remake = true;
    m_writes.clear();
}

void CellTexture::write(const QRect &rect, QByteArray bytes)
{
    m_writes.emplace_back(rect, std::move(bytes));
}

qint64 CellTexture::comparisonKey() const
{
    return qint64(qintptr(this));
}

void CellTexture::commitTextureOperations(QRhi *rhi, QRhiResourceUpdateBatch *resourceUpdates)
{
    if (m_remake) {
        m_remake = false;
        if (m_texture) {
            m_texture->deleteLater();
            m_texture = nullptr;
        }
        if (!m_size.isEmpty()) {
            m_texture = rhi->newTexture(QRhiTexture::R8, m_size);
            if (!m_texture->create()) {
                qWarning("rinne: no R8 texture of %dx%d", m_size.width(), m_size.height());
                delete m_texture;
                m_texture = nullptr;
            }
        }
    }
    if (m_texture && !m_writes.empty()) {
        QVarLengthArray<QRhiTextureUploadEntry, 4> entries;
        for (const auto &[rect, bytes] : m_writes) {
            QRhiTextureSubresourceUploadDescription d(bytes);
            d.setDestinationTopLeft(rect.topLeft());
            d.setSourceSize(rect.size());
            entries.append(QRhiTextureUploadEntry(0, 0, d));
        }
        QRhiTextureUploadDescription description;
        description.setEntries(entries.cbegin(), entries.cend());
        resourceUpdates->uploadTexture(m_texture, description);
    }
    m_writes.clear();
}

CellMaterial::CellMaterial()
{
    // the shader reads the item-local position from the vertices: they must never be merged into another space
    setFlag(RequiresFullMatrix);
}

QSGMaterialType *CellMaterial::type() const
{
    static QSGMaterialType type;
    return &type;
}

QSGMaterialShader *CellMaterial::createShader(QSGRendererInterface::RenderMode) const
{
    return new CellShader;
}

int CellMaterial::compare(const QSGMaterial *other) const
{
    const auto *o = static_cast<const CellMaterial *>(other);
    if (texture != o->texture)
        return texture < o->texture ? -1 : 1;
    if (mask != o->mask)
        return mask < o->mask ? -1 : 1;
    return std::memcmp(&uniforms, &o->uniforms, sizeof uniforms);
}

CellNode::CellNode()
    : m_geometry(QSGGeometry::defaultAttributes_Point2D(), 4)
{
    m_geometry.setDrawingMode(QSGGeometry::DrawTriangleStrip);
    m_material.texture = &m_texture;
    m_material.mask = &m_mask;
    showAll();
    setGeometry(&m_geometry);
    setMaterial(&m_material);
}

void CellNode::showAll()
{
    m_mask.resize(QSize(1, 1));
    m_mask.write(QRect(0, 0, 1, 1), QByteArray(1, char(1)));
}

void CellNode::setRect(const QRectF &rect)
{
    QSGGeometry::updateRectGeometry(&m_geometry, rect);
    markDirty(DirtyGeometry);
}

} // namespace rinne
