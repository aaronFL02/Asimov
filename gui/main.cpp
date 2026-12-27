#include "mainwindow.h"

#include <QApplication>
#include <QColor>
#include <QDebug>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QIcon>
#include <QPalette>
#include <QStyleFactory>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // 1. Force cross-platform Fusion style
    a.setStyle(QStyleFactory::create("Fusion"));

    QPalette darkPalette;
    darkPalette.setColor(QPalette::Window, QColor(0x0a, 0x0a, 0x0a));
    darkPalette.setColor(QPalette::WindowText, QColor(0xf2, 0xf2, 0xf2));
    darkPalette.setColor(QPalette::Base, QColor(0x14, 0x14, 0x14));
    darkPalette.setColor(QPalette::AlternateBase, QColor(0x0f, 0x0f, 0x0f));
    darkPalette.setColor(QPalette::Text, QColor(0xf2, 0xf2, 0xf2));
    darkPalette.setColor(QPalette::Button, QColor(0x1f, 0x1f, 0x1f));
    darkPalette.setColor(QPalette::ButtonText, QColor(0xe5, 0xe5, 0xe5));
    darkPalette.setColor(QPalette::Highlight, QColor(0x3a, 0x3a, 0x3a));
    darkPalette.setColor(QPalette::HighlightedText, QColor(0xff, 0xff, 0xff));
    darkPalette.setColor(QPalette::Disabled, QPalette::Text, QColor(0x52, 0x52, 0x52));
    darkPalette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x52, 0x52, 0x52));
    a.setPalette(darkPalette);

    // 2. App / window icon (title bar, dialogs, and running taskbar)
    const QString iconPath = QStringLiteral(":/icons/galacticEmpirePNG.png");
    if (QFile::exists(iconPath)) {
        a.setWindowIcon(QIcon(iconPath));
    } else {
        qWarning() << "Could not find" << iconPath << "— check resources.qrc path";
    }

    // 3. Load bundled Inter font (keep your exact paths from resources.qrc)
    const int uiId = QFontDatabase::addApplicationFont(":/fonts/Inter/static/Inter_18pt-Regular.ttf");
    QFontDatabase::addApplicationFont(":/fonts/Inter/static/Inter_18pt-Medium.ttf");
    QFontDatabase::addApplicationFont(":/fonts/Inter/static/Inter_18pt-SemiBold.ttf");
    QFontDatabase::addApplicationFont(":/fonts/Inter/static/Inter_18pt-Bold.ttf");
    if (uiId != -1) {
        const QStringList families = QFontDatabase::applicationFontFamilies(uiId);
        if (!families.isEmpty()) {
            a.setFont(QFont(families.first(), 10));
        }
    } else {
        qWarning() << "Could not load Inter_18pt-Regular.ttf — check resources.qrc path";
    }

    // 4. Apply global QSS stylesheet
    QFile styleFile(":/themes/asimov_dark.qss");
    if (styleFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        a.setStyleSheet(QString::fromUtf8(styleFile.readAll()));
        styleFile.close();
    } else {
        qWarning() << "Could not load asimov_dark.qss — check resources.qrc path";
    }

    MainWindow w;
    w.showMaximized();
    return a.exec();
}
