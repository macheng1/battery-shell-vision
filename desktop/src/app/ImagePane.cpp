#include "app/ImagePane.h"

#include <QLabel>
#include <QPainter>
#include <QResizeEvent>
#include <QVBoxLayout>

namespace bsv {

class ImageCanvas : public QWidget {
public:
    explicit ImageCanvas(const QString& emptyText, QWidget* parent = nullptr)
        : QWidget(parent)
        , m_emptyText(emptyText)
    {
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setMinimumSize(280, 220);
    }

    void setImage(const QImage& image)
    {
        m_image = image;
        m_cache = QPixmap();
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.fillRect(rect(), QColor(QStringLiteral("#101316")));

        const QRect frame = rect().adjusted(12, 12, -12, -12);
        if (m_image.isNull()) {
            painter.setPen(QPen(QColor(QStringLiteral("#5c6770")), 1));
            const int arm = 22;
            const QPoint corners[4] = {frame.topLeft(), frame.topRight(), frame.bottomLeft(), frame.bottomRight()};
            const QPoint directions[4] = {QPoint(1, 1), QPoint(-1, 1), QPoint(1, -1), QPoint(-1, -1)};
            for (int i = 0; i < 4; ++i) {
                const QPoint origin = corners[i];
                const QPoint direction = directions[i];
                painter.drawLine(origin, origin + QPoint(direction.x() * arm, 0));
                painter.drawLine(origin, origin + QPoint(0, direction.y() * arm));
            }
            painter.setPen(QColor(QStringLiteral("#8b949e")));
            painter.drawText(frame, Qt::AlignCenter, m_emptyText);
            return;
        }

        painter.setPen(QPen(QColor(QStringLiteral("#243038")), 1));
        painter.drawLine(frame.center().x(), frame.top(), frame.center().x(), frame.bottom());
        painter.drawLine(frame.left(), frame.center().y(), frame.right(), frame.center().y());

        if (m_cache.isNull()) {
            const QSize target(qMax(1, frame.width()), qMax(1, frame.height()));
            m_cache = QPixmap::fromImage(m_image.scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        }
        const int x = frame.left() + (frame.width() - m_cache.width()) / 2;
        const int y = frame.top() + (frame.height() - m_cache.height()) / 2;
        painter.drawPixmap(x, y, m_cache);
        painter.setPen(QPen(QColor(QStringLiteral("#5c6770")), 1));
        painter.drawRect(QRect(x, y, m_cache.width(), m_cache.height()).adjusted(0, 0, -1, -1));
    }

    void resizeEvent(QResizeEvent* event) override
    {
        QWidget::resizeEvent(event);
        m_cache = QPixmap();
        update();
    }

private:
    QString m_emptyText;
    QImage m_image;
    mutable QPixmap m_cache;
};

ImagePane::ImagePane(const QString& title, const QString& emptyText, QWidget* parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("imagePane"));
    setFrameShape(QFrame::NoFrame);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* titleLabel = new QLabel(title, this);
    titleLabel->setObjectName(QStringLiteral("paneTitle"));

    m_canvas = new ImageCanvas(emptyText, this);
    m_caption = new QLabel(QStringLiteral("未加载"), this);
    m_caption->setObjectName(QStringLiteral("paneCaption"));

    layout->addWidget(titleLabel);
    layout->addWidget(m_canvas, 1);
    layout->addWidget(m_caption);
}

void ImagePane::setImage(const QImage& image, const QString& caption)
{
    m_canvas->setImage(image);
    m_caption->setText(caption);
}

void ImagePane::clearImage(const QString& caption)
{
    m_canvas->setImage(QImage());
    m_caption->setText(caption);
}

} // namespace bsv
