#pragma once

#include "Pattern.h"

#include <QColor>
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

namespace rinne {

// A pattern's cells, still: the compass's thumbnails and the ghost of an armed pattern. Square cells of `cell` px (0:
// the largest whole size that fits the item, smaller only when even 1 px does not fit), centred in the item; a 1 px gap
// between cells of 4 px and more. Its dying cells are dimmer, stage after stage. One upload when the pattern changes,
// nothing after.
class PatternImage : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString pattern READ pattern WRITE setPattern NOTIFY patternChanged)   // RLE or plaintext
    Q_PROPERTY(int symmetry READ symmetry WRITE setSymmetry NOTIFY patternChanged)   // 0 .. 7, as Pattern::transformed
    Q_PROPERTY(qreal cell MEMBER m_cell NOTIFY lookChanged)
    Q_PROPERTY(QColor color MEMBER m_color NOTIFY lookChanged)
    Q_PROPERTY(int cols READ cols NOTIFY patternChanged)   // its size in cells, turned
    Q_PROPERTY(int rows READ rows NOTIFY patternChanged)

public:
    explicit PatternImage(QQuickItem *parent = nullptr);

    QString pattern() const { return m_text; }
    void setPattern(const QString &text);
    int symmetry() const { return m_symmetry; }
    void setSymmetry(int symmetry);
    int cols() const { return m_cells.width; }
    int rows() const { return m_cells.height; }

signals:
    void patternChanged();
    void lookChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

private:
    void parse();

    QString m_text;
    int m_symmetry = 0;
    qreal m_cell = 0;
    QColor m_color = QColor(0xFF, 0xFF, 0xFF);
    Pattern m_cells;
    int m_stages = 0;   // the last dying stage it has
    bool m_fresh = true;
};

} // namespace rinne
