#pragma once

#include <QFrame>
#include <QImage>

class QLabel;

namespace bsv {

class ImageCanvas;

// 侧面或口部的视口。空闲时画取景框，避免看起来像空白卡片。
class ImagePane : public QFrame {
public:
    explicit ImagePane(const QString& title, const QString& emptyText, QWidget* parent = nullptr);

    void setImage(const QImage& image, const QString& caption);
    void clearImage(const QString& caption);

private:
    ImageCanvas* m_canvas = nullptr;
    QLabel* m_caption = nullptr;
};

} // namespace bsv
