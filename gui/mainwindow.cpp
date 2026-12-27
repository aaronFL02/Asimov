#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "arcgaugewidget.h"
#include "mazewidget.h"
#include "segmentedtoggle.h"
#include "graphpanelwidget.h"
#include "telemetrytablemodel.h"

#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPalette>
#include <QProgressBar>
#include <QStyle>
#include <QTimer>
#include <QtGlobal>
#include <QStackedWidget>
#include <QPushButton>
#include <QSplitter>
#include <QVBoxLayout>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QFileInfo>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QPolygonF>
#include <QSize>
#include <QAbstractItemView>
#include <QDateTime>
#include <QFileDialog>
#include <QHeaderView>
#include <QMessageBox>
#include <QStandardPaths>

namespace {

enum class SensorWallState { Clear, Detected, TooClose };
enum class DistBarState { Normal, CellReached, ThresholdExceeded };

void setSensorWallState(QProgressBar *bar, SensorWallState state)
{
    if (!bar)
        return;

    QString value = QStringLiteral("clear");
    if (state == SensorWallState::Detected)
        value = QStringLiteral("detected");
    else if (state == SensorWallState::TooClose)
        value = QStringLiteral("tooClose");

    if (bar->property("wallState").toString() == value)
        return;

    bar->setProperty("wallState", value);
    bar->style()->unpolish(bar);
    bar->style()->polish(bar);
    bar->update();
}

QPixmap renderControlGlyph(bool isStop, const QColor &color)
{
    QPixmap pm(24, 24);
    pm.setDevicePixelRatio(2.0); // crisp 12x12 logical icon on HiDPI displays
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(color);

    if (isStop) {
        p.drawRoundedRect(QRectF(2.0, 2.0, 8.0, 8.0), 1.2, 1.2);
    } else {
        QPolygonF tri;
        tri << QPointF(2.5, 1.5) << QPointF(10.5, 6.0) << QPointF(2.5, 10.5);
        p.drawPolygon(tri);
    }
    return pm;
}

QIcon makeRunToggleIcon(bool isStop, const QColor &normalColor, const QColor &hoverColor)
{
    QIcon icon;
    icon.addPixmap(renderControlGlyph(isStop, normalColor), QIcon::Normal);
    icon.addPixmap(renderControlGlyph(isStop, hoverColor), QIcon::Active);
    return icon;
}

void setDistanceBarState(QProgressBar *bar, DistBarState state)
{
    if (!bar)
        return;

    QString value = QStringLiteral("normal");
    if (state == DistBarState::CellReached)
        value = QStringLiteral("cell");
    else if (state == DistBarState::ThresholdExceeded)
        value = QStringLiteral("alert");

    if (bar->property("distState").toString() == value)
        return;

    bar->setProperty("distState", value);
    bar->style()->unpolish(bar);
    bar->style()->polish(bar);
    bar->update();
}

void updateDistanceBar(QProgressBar *bar, QLabel *lbl,
                       double distMm, double cellSizeMm,
                       double alertThresholdMm)
{
    if (lbl)
        lbl->setText(QString::number(distMm, 'f', 1));

    if (!bar)
        return;

    const int clamped = qBound(bar->minimum(), qRound(distMm), bar->maximum());
    bar->setValue(clamped);

    DistBarState state = DistBarState::Normal;
    if (distMm >= alertThresholdMm)
        state = DistBarState::ThresholdExceeded;
    else if (distMm >= cellSizeMm)
        state = DistBarState::CellReached;

    setDistanceBarState(bar, state);
}

bool ensureWritableJson(const QString &resourcePath,
                        const QString &destPath,
                        QString *errorOut = nullptr)
{
    if (QFileInfo::exists(destPath))
        return true;

    QDir().mkpath(QFileInfo(destPath).absolutePath());
    if (!QFile::copy(resourcePath, destPath)) {
        if (errorOut)
            *errorOut = QStringLiteral("Failed to copy %1 -> %2").arg(resourcePath, destPath);
        return false;
    }

    // Files copied from Qt resources start read-only; make writable for edits
    QFile::setPermissions(destPath,
                          QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                              QFileDevice::ReadGroup | QFileDevice::ReadOther);
    return true;
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    // --- Startup tab & BLE bar ---
    ui->tabWidget_main->setCurrentIndex(0);
    ui->lbl_bleStatus->setText(QStringLiteral("Disconnected"));
    ui->lbl_packetRate->setText(QStringLiteral("0 Hz | 0 err"));

    // --- Run Controls: dual-state Play / Stop toggle ---
    m_playIcon = makeRunToggleIcon(false, QColor(0xf2, 0xf2, 0xf2), QColor(0xff, 0xff, 0xff));
    m_stopIcon = makeRunToggleIcon(true,  QColor(0xfc, 0xa5, 0xa5), QColor(0xff, 0xff, 0xff));

    ui->btn_stop->setCheckable(true);
    ui->btn_stop->setIconSize(QSize(11, 11));
    ui->btn_stop->setMinimumWidth(112); // prevents neighboring buttons shifting on text swap
    setRunActive(false, QStringLiteral("IDLE"));

    connect(ui->btn_stop, &QPushButton::clicked, this, [this](bool checked) {
        setRunActive(checked, checked ? QStringLiteral("RUNNING") : QStringLiteral("STOPPED"));
        // Once BLE is wired: send START_RUN when checked == true, STOP_RUN when checked == false
    });

    connect(ui->btn_reset, &QPushButton::clicked, this, [this]() {
        setRunActive(false, QStringLiteral("IDLE"));
        ui->lbl_runTime->setText(QStringLiteral("00:00.00"));
    });

    // Keep typing + blinking cursor in spin_mazeSize without highlight flash
    if (auto *edit = ui->spin_mazeSize->findChild<QLineEdit *>()) {
        QPalette pal = edit->palette();
        pal.setColor(QPalette::Highlight, Qt::transparent);
        pal.setColor(QPalette::HighlightedText, pal.color(QPalette::Text));
        edit->setPalette(pal);

        connect(ui->spin_mazeSize, &QSpinBox::valueChanged, this, [edit](int) {
            QTimer::singleShot(0, edit, &QLineEdit::deselect);
        });
    }

    // --- Position: Cell card typography & clean center hairline ---
    ui->verticalLayout_13->setContentsMargins(0, 0, 0, 0);
    ui->verticalLayout_5->setContentsMargins(0, 0, 0, 0);
    ui->horizontalLayout_11->setStretch(0, 1);
    ui->horizontalLayout_11->setStretch(1, 0);
    ui->horizontalLayout_11->setStretch(2, 1);

    ui->divider_cell->setFrameShape(QFrame::NoFrame);
    ui->divider_cell->setFixedSize(1, 30);
    ui->divider_cell->setStyleSheet(QStringLiteral("background-color: #2e2e2e; border: none;"));

    ui->x_coordinate_lbl->setText(QStringLiteral("0"));
    ui->y_coordinate_lbl->setText(QStringLiteral("0"));
    ui->x_coordinate_lbl->setStyleSheet(QStringLiteral("font-size: 22px; font-weight: 700; color: #f5f5f5;"));
    ui->y_coordinate_lbl->setStyleSheet(QStringLiteral("font-size: 22px; font-weight: 700; color: #f5f5f5;"));
    ui->lbl_x_cor->setText(QStringLiteral("X"));
    ui->lbl_y_cor->setText(QStringLiteral("Y"));
    ui->lbl_x_cor->setStyleSheet(QStringLiteral("font-size: 10px; font-weight: 600; color: #8c8c8c;"));
    ui->lbl_y_cor->setStyleSheet(QStringLiteral("font-size: 10px; font-weight: 600; color: #8c8c8c;"));

    // --- Position: Direction ---
    ui->lbl_dirArrow->setText(QStringLiteral("↑"));
    ui->lbl_dirText->setText(QStringLiteral("N"));
    ui->lbl_dirArrow->setStyleSheet(QStringLiteral("font-size: 18px; font-weight: 700; color: #f5f5f5;"));
    ui->lbl_dirText->setStyleSheet(QStringLiteral("font-size: 10px; font-weight: 600; color: #8c8c8c;"));

    // --- Numeric readout emphasis on Velocities & Total Distance ---
    const QString numStyle = QStringLiteral("font-size: 15px; font-weight: 600; color: #f5f5f5;");
    for (QLabel *lbl : {ui->lbl_velLeft, ui->lbl_velRight, ui->lbl_distTotal}) {
        lbl->setStyleSheet(numStyle);
    }

    // --- Position: Total Distance bar at 0.0 mm ---
    ui->bar_totalDist->setTextVisible(false);
    ui->bar_totalDist->setFixedHeight(12);
    ui->bar_totalDist->setRange(0, 360);
    updateDistanceBar(ui->bar_totalDist, ui->lbl_distTotal, 0.0, 180.0, 300.0);

    // --- Velocities: monochrome gauges zeroed out ---
    ui->gauge_velForward->setMode(ArcGaugeWidget::Mode::Forward);
    ui->gauge_velForward->setRange(0.0, 1500.0);
    ui->gauge_velForward->setUnit(QStringLiteral("mm/s"));
    ui->gauge_velForward->setDecimals(1);
    ui->gauge_velForward->setAccentColor(QColor(0xe5, 0xe5, 0xe5));
    ui->gauge_velForward->setAlertColor(QColor(0xef, 0x44, 0x44));
    ui->gauge_velForward->setAlertThreshold(1200.0);
    ui->gauge_velForward->setValue(0.0);

    ui->gauge_velAngular->setMode(ArcGaugeWidget::Mode::Angular);
    ui->gauge_velAngular->setRange(-10.0, 10.0);
    ui->gauge_velAngular->setUnit(QStringLiteral("rad/s"));
    ui->gauge_velAngular->setDecimals(2);
    ui->gauge_velAngular->setAccentColor(QColor(0xd4, 0xd4, 0xd4));
    ui->gauge_velAngular->setAlertColor(QColor(0xef, 0x44, 0x44));
    ui->gauge_velAngular->setAlertThreshold(7.5);
    ui->gauge_velAngular->setValue(0.0);

    ui->lbl_velLeft->setText(QStringLiteral("0.0"));
    ui->lbl_velRight->setText(QStringLiteral("0.0"));

    // --- Sensors: bottom-to-top, zeroed out, clear state ---
    for (QProgressBar *bar : {ui->bar_sensorL, ui->bar_sensorFL,
                              ui->bar_sensorFR, ui->bar_sensorR}) {
        bar->setRange(0, 250);
        bar->setInvertedAppearance(false);
        bar->setTextVisible(false);
        bar->setFixedWidth(18);
        bar->setValue(0);
        setSensorWallState(bar, SensorWallState::Clear);
    }
    for (QLabel *lbl : {ui->sensorL_lbl, ui->sensorFL_lbl,
                        ui->sensorFR_lbl, ui->sensorR_lbl}) {
        lbl->setText(QStringLiteral("0"));
    }

    // --- Maze: outer walls only, robot at (0, 0) facing North, center goal ---
    ui->widget_maze->setMazeSize(ui->spin_mazeSize->value());
    ui->widget_maze->setShowManhattan(ui->check_manhattanDistance->isChecked());

    connect(ui->spin_mazeSize, &QSpinBox::valueChanged,
            ui->widget_maze, &MazeWidget::setMazeSize);
    connect(ui->check_manhattanDistance, &QCheckBox::toggled,
            ui->widget_maze, &MazeWidget::setShowManhattan);

    // --- Logs: Sliding toggle switches BOTH top controls and main content ---
    ui->toggle_logsView->setLabels(QStringLiteral("Raw Data"), QStringLiteral("Graphs"));
    ui->toggle_logsView->setCurrentIndex(0, false);
    ui->stack_logsControls->setCurrentIndex(0);
    ui->stack_logsContent->setCurrentIndex(0);

    ui->toggle_logsView->setFlipOnAnyClick(true);

    connect(ui->toggle_logsView, &SegmentedToggle::currentIndexChanged,
            ui->stack_logsControls, &QStackedWidget::setCurrentIndex);
    connect(ui->toggle_logsView, &SegmentedToggle::currentIndexChanged,
            ui->stack_logsContent, &QStackedWidget::setCurrentIndex);

    // --- Seed writable data/variables.json & data/schemas.json next to gui.exe, then load ---
    const QString dataDir = QCoreApplication::applicationDirPath() + QStringLiteral("/data");
    const QString varsPath = dataDir + QStringLiteral("/variables.json");
    const QString profilesPath = dataDir + QStringLiteral("/schemas.json");

    QString schemaErr;
    if (!ensureWritableJson(QStringLiteral(":/schemas/variables.json"), varsPath, &schemaErr)) {
        qWarning() << schemaErr << "— loading embedded variables.json read-only";
        if (!m_schema.loadFromJsonFile(QStringLiteral(":/schemas/variables.json"), &schemaErr))
            qWarning() << "Failed to load embedded variables.json -" << schemaErr;
    } else if (!m_schema.loadFromJsonFile(varsPath, &schemaErr)) {
        qWarning() << "Failed to load" << varsPath << "-" << schemaErr;
    } else {
        qDebug() << "Loaded" << m_schema.channels().size() << "variables from" << varsPath;
    }

    if (!ensureWritableJson(QStringLiteral(":/schemas/schemas.json"), profilesPath, &schemaErr)) {
        qWarning() << schemaErr << "— loading embedded schemas.json read-only";
        if (!m_schema.loadProfilesFromJsonFile(QStringLiteral(":/schemas/schemas.json"), &schemaErr))
            qWarning() << "Failed to load embedded schemas.json -" << schemaErr;
    } else if (!m_schema.loadProfilesFromJsonFile(profilesPath, &schemaErr)) {
        qWarning() << "Failed to load" << profilesPath << "-" << schemaErr;
    } else {
        qDebug() << "Loaded" << m_schema.profiles().size() << "profiles from" << profilesPath;
    }

    m_liveSession.setSchema(m_schema);
    m_dumpSession.setSchema(m_schema);

    // Populate the top-bar Profile dropdown cleanly without firing premature signals
    ui->comboBox_schema->blockSignals(true);
    ui->comboBox_schema->clear();
    for (const SchemaProfile &p : m_schema.profiles()) {
        ui->comboBox_schema->addItem(p.name, static_cast<int>(p.schemaId));
    }
    ui->comboBox_schema->blockSignals(false);

    // Populate the Logs Data Source dropdown (applies to Raw Data, Graphs & Export CSV)
    ui->comboBox_runSource->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    ui->comboBox_runSource->setMinimumWidth(150);    ui->comboBox_runSource->blockSignals(true);
    ui->comboBox_runSource->clear();
    ui->comboBox_runSource->addItem(QStringLiteral("Runtime (Live)"), 0);
    ui->comboBox_runSource->addItem(QStringLiteral("Last Run Dump"), 1);
    ui->comboBox_runSource->setCurrentIndex(0);
    ui->comboBox_runSource->blockSignals(false);

    connect(ui->comboBox_runSource, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx == 0)
            setActiveSession(&m_liveSession);
        else if (idx == 1)
            setActiveSession(&m_dumpSession);
    });

    // --- Logs -> Raw Data: table model, auto-scroll, and CSV export ---
    m_tableModel = new TelemetryTableModel(this);
    m_tableModel->setSession(&m_liveSession);
    if (ui->comboBox_schema->count() > 0) {
        m_tableModel->setActiveProfile(
            static_cast<quint8>(ui->comboBox_schema->currentData().toInt()));
    }

    ui->tableView_raw->setModel(m_tableModel);
    ui->tableView_raw->setAlternatingRowColors(true);
    ui->tableView_raw->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableView_raw->setSelectionMode(QAbstractItemView::ExtendedSelection);
    ui->tableView_raw->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableView_raw->setSortingEnabled(false); // keep chronological sample order
    ui->tableView_raw->verticalHeader()->setDefaultSectionSize(24);
    ui->tableView_raw->verticalHeader()->setMinimumWidth(46);
    ui->tableView_raw->horizontalHeader()->setDefaultSectionSize(115);
    ui->tableView_raw->horizontalHeader()->setStretchLastSection(false);

    connect(m_tableModel, &QAbstractItemModel::rowsInserted, this, [this]() {
        if (ui->chk_autoScroll->isChecked())
            ui->tableView_raw->scrollToBottom();
    });

    connect(ui->btn_exportCsv, &QPushButton::clicked, this, [this]() {
        if (!m_tableModel || m_tableModel->rowCount() == 0) {
            QMessageBox::information(this, QStringLiteral("Export CSV"),
                                     QStringLiteral("No telemetry rows to export yet."));
            return;
        }

        const QString sourceTag = (ui->comboBox_runSource->currentIndex() == 1)
                                      ? QStringLiteral("dump")
                                      : QStringLiteral("live");
        const QString fileName = QStringLiteral("asimov_%1_%2.csv")
                                     .arg(sourceTag,
                                          QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")));
        const QString defaultPath = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
                                    + QLatin1Char('/') + fileName;

        const QString path = QFileDialog::getSaveFileName(
            this,
            QStringLiteral("Export Telemetry CSV"),
            defaultPath,
            QStringLiteral("CSV Files (*.csv);;All Files (*)"));

        if (path.isEmpty())
            return;

        QString err;
        if (!m_tableModel->exportToCsv(path, &err))
            QMessageBox::warning(this, QStringLiteral("Export Failed"), err);
    });

    // Switching the top-bar Profile updates all open graph panels and the table
    connect(ui->comboBox_schema, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (idx < 0)
            return;
        const quint8 schemaId = static_cast<quint8>(ui->comboBox_schema->itemData(idx).toInt());
        for (GraphPanelWidget *panel : std::as_const(m_graphPanels)) {
            panel->setActiveProfile(schemaId);
        }

        if (m_tableModel)
            m_tableModel->setActiveProfile(schemaId);

        // Once BLE is wired: if connected & idle, send SET_PROFILE(schemaId, wireIds[]) here
    });

    // --- Logs -> Graphs: 1 to 3 stacked NeoQCP plots inside a vertical QSplitter ---
    auto *graphsLayout = new QVBoxLayout(ui->widget_graphsHost);
    graphsLayout->setContentsMargins(0, 0, 0, 0);

    m_graphsSplitter = new QSplitter(Qt::Vertical, ui->widget_graphsHost);
    m_graphsSplitter->setChildrenCollapsible(false);
    graphsLayout->addWidget(m_graphsSplitter);

    auto updateGraphButtons = [this]() {
        ui->btn_addGraph->setEnabled(m_graphPanels.size() < 3);
        ui->btn_removeGraph->setEnabled(m_graphPanels.size() > 1);
    };

    auto addGraphPanel = [this, updateGraphButtons]() {
        if (m_graphPanels.size() >= 3)
            return;

        const int idx = m_graphPanels.size() + 1;
        auto *panel = new GraphPanelWidget(QStringLiteral("Graph %1").arg(idx), m_graphsSplitter);
        panel->setSchema(&m_schema);
        if (ui->comboBox_schema->count() > 0)
            panel->setActiveProfile(static_cast<quint8>(ui->comboBox_schema->currentData().toInt()));
        panel->setSession(ui->comboBox_runSource->currentIndex() == 1
                              ? &m_dumpSession
                              : &m_liveSession);

        m_graphsSplitter->addWidget(panel);
        m_graphPanels.append(panel);

        QList<int> sizes;
        sizes.reserve(m_graphPanels.size());
        for (int i = 0; i < m_graphPanels.size(); ++i)
            sizes.append(200);
        m_graphsSplitter->setSizes(sizes);

        updateGraphButtons();
    };

    auto removeGraphPanel = [this, updateGraphButtons]() {
        if (m_graphPanels.size() <= 1)
            return;

        GraphPanelWidget *panel = m_graphPanels.takeLast();
        panel->setParent(nullptr);
        panel->deleteLater();
        updateGraphButtons();
    };

    connect(ui->btn_addGraph, &QPushButton::clicked, this, addGraphPanel);
    connect(ui->btn_removeGraph, &QPushButton::clicked, this, removeGraphPanel);

    addGraphPanel(); // Start with 1 empty plot on launch
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::setRunActive(bool running, const QString &statusText)
{
    m_isRunning = running;

    ui->btn_stop->blockSignals(true);
    ui->btn_stop->setChecked(running);
    ui->btn_stop->setText(running ? QStringLiteral("Stop Run") : QStringLiteral("Play Run"));
    ui->btn_stop->setIcon(running ? m_stopIcon : m_playIcon);
    ui->btn_stop->setToolTip(running ? QStringLiteral("Stop the active run")
                                     : QStringLiteral("Start a run"));
    ui->btn_stop->blockSignals(false);

    if (!statusText.isEmpty())
        ui->lbl_runStatus->setText(statusText);
    else
        ui->lbl_runStatus->setText(running ? QStringLiteral("RUNNING") : QStringLiteral("STOPPED"));
}

void MainWindow::setActiveSession(const TelemetrySession *session)
{
    if (m_tableModel)
        m_tableModel->setSession(session);

    for (GraphPanelWidget *panel : std::as_const(m_graphPanels))
        panel->setSession(session);
}
