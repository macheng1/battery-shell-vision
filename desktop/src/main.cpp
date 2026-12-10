#include "app/MainWindow.h"
#include "app/SmokeTest.h"

#include <QApplication>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QPalette>
#include <QStyleFactory>
#include <QTextStream>

namespace {

void applyCjkFont()
{
    const QStringList preferred = {
        QStringLiteral("WenQuanYi Micro Hei"),
        QStringLiteral("Noto Sans CJK SC"),
        QStringLiteral("Noto Sans SC"),
        QStringLiteral("Source Han Sans SC"),
        QStringLiteral("Microsoft YaHei"),
        QStringLiteral("SimHei"),
        QStringLiteral("Droid Sans Fallback"),
    };
    QFontDatabase database;
    const QStringList families = database.families();
    for (const QString& family : preferred) {
        if (families.contains(family)) {
            QFont font(family);
            font.setPointSize(10);
            QApplication::setFont(font);
            return;
        }
    }
}

void applyDarkPalette()
{
    QPalette palette;
    const QColor window(QStringLiteral("#1c2024"));
    const QColor text(QStringLiteral("#d5dbe1"));
    const QColor base(QStringLiteral("#101316"));
    palette.setColor(QPalette::Window, window);
    palette.setColor(QPalette::WindowText, text);
    palette.setColor(QPalette::Base, base);
    palette.setColor(QPalette::AlternateBase, QColor(QStringLiteral("#1a1f24")));
    palette.setColor(QPalette::Text, text);
    palette.setColor(QPalette::Button, QColor(QStringLiteral("#323940")));
    palette.setColor(QPalette::ButtonText, QColor(QStringLiteral("#e7ebef")));
    palette.setColor(QPalette::Highlight, QColor(QStringLiteral("#3d4650")));
    palette.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#f3f5f7")));
    palette.setColor(QPalette::ToolTipBase, QColor(QStringLiteral("#2a3036")));
    palette.setColor(QPalette::ToolTipText, QColor(QStringLiteral("#f3f5f7")));
    palette.setColor(QPalette::PlaceholderText, QColor(QStringLiteral("#8b949e")));
    QApplication::setPalette(palette);
}

} // namespace

int main(int argc, char* argv[])
{
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif

    QApplication application(argc, argv);
    QApplication::setApplicationName(QStringLiteral("battery-shell-hmi"));
    QApplication::setApplicationDisplayName(QStringLiteral("7号电池壳视觉检测"));
    QApplication::setOrganizationName(QStringLiteral("battery-shell-vision"));
    if (QStyleFactory::keys().contains(QStringLiteral("Fusion"))) {
        QApplication::setStyle(QStringLiteral("Fusion"));
    }
    applyDarkPalette();
    applyCjkFont();

    QFile styleFile(QStringLiteral(":/console.qss"));
    if (styleFile.open(QIODevice::ReadOnly)) {
        application.setStyleSheet(QString::fromUtf8(styleFile.readAll()));
    }

    if (application.arguments().contains(QStringLiteral("--smoke"))) {
        return bsv::runSmoke(application);
    }
    if (application.arguments().contains(QStringLiteral("--help"))) {
        QTextStream stream(stdout);
        stream << QStringLiteral("7号电池壳视觉检测 桌面框架\n")
               << QStringLiteral("  battery-shell-hmi           打开工控界面\n")
               << QStringLiteral("  battery-shell-hmi --smoke   无界面自检（桩流水线与联锁）\n");
        return 0;
    }

    bsv::MainWindow window;
    window.show();
    return application.exec();
}
