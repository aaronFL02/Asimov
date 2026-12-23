#include "mainwindow.h"

#include <QApplication>
#include <QDebug>
#include <QFont>
#include <QFontDatabase>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    const int uiId = QFontDatabase::addApplicationFont(":/fonts/Inter/static/Inter_18pt-Regular.ttf");
    QFontDatabase::addApplicationFont(":/fonts/Inter/static/Inter_18pt-Medium.ttf");
    QFontDatabase::addApplicationFont(":/fonts/Inter/static/Inter_18pt-SemiBold.ttf");
    QFontDatabase::addApplicationFont(":/fonts/Inter/static/Inter_18pt-Bold.ttf");

    if (uiId != -1) {
        const QStringList families = QFontDatabase::applicationFontFamilies(uiId);
        if (!families.isEmpty()) {
            QFont uiFont(families.first(), 10);
            a.setFont(uiFont);
        }
    } else {
        qWarning() << "Could not load Inter_18pt-Regular.ttf — check resources.qrc path";
    }

    MainWindow w;
    w.showMaximized();
    return a.exec();
}
