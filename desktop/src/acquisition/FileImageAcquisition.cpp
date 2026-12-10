#include "acquisition/FileImageAcquisition.h"

#include <QDateTime>
#include <QFileInfo>
#include <QImage>

namespace bsv {

bool FileImageAcquisition::loadFile(const QString& path, Frame& frame, QString& error) const
{
    frame = Frame{};
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile()) {
        error = QStringLiteral("文件不存在：%1").arg(path);
        return false;
    }

    QImage image(path);
    if (image.isNull()) {
        error = QStringLiteral("无法读取图像：%1").arg(path);
        return false;
    }

    frame.sourcePath = info.absoluteFilePath();
    frame.view = inferView(path);
    frame.image = image;
    frame.timestampMs = QDateTime::currentMSecsSinceEpoch();
    error.clear();
    return true;
}

ViewKind FileImageAcquisition::inferView(const QString& path) const
{
    const QString name = QFileInfo(path).fileName().toLower();
    if (name.contains(QStringLiteral("mouth"))
        || name.contains(QStringLiteral("口"))
        || name.contains(QStringLiteral("top"))) {
        return ViewKind::Mouth;
    }
    if (name.contains(QStringLiteral("side")) || name.contains(QStringLiteral("侧"))) {
        return ViewKind::Side;
    }
    return ViewKind::Unknown;
}

} // namespace bsv
