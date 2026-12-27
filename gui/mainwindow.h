#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QVector>
#include <QIcon>
#include <QString>

#include "telemetryschema.h"
#include "telemetrysession.h"

class GraphPanelWidget;
class QSplitter;
class TelemetryTableModel;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();
    void setRunActive(bool running, const QString &statusText = QString());
    void setActiveSession(const TelemetrySession *session);

private:
    Ui::MainWindow *ui;
    QSplitter *m_graphsSplitter = nullptr;
    QVector<GraphPanelWidget *> m_graphPanels;
    TelemetrySchema m_schema;
    TelemetrySession m_liveSession;   // lightweight 10-20 Hz stream during run
    TelemetrySession m_dumpSession;   // full 0.5-1 kHz post-run SPI -> ESP32 -> BLE dump
    TelemetryTableModel *m_tableModel = nullptr;
    bool m_isRunning = false;
    QIcon m_playIcon;
    QIcon m_stopIcon;
};
#endif // MAINWINDOW_H
