#include "mainwindow.h"
#include "arcgaugewidget.h"
#include "mazewidget.h"
#include "ui_mainwindow.h"

#include <QStyle>
#include <QLineEdit>
#include <QPalette>
#include <QTimer>

enum class SensorWallState { Clear, Detected, TooClose };

static void setSensorWallState(QProgressBar *bar, SensorWallState state)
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

enum class DistBarState { Normal, CellReached, ThresholdExceeded };

static void setDistanceBarState(QProgressBar *bar, DistBarState state)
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

static void updateDistanceBar(QProgressBar *bar, QLabel *lbl,
                              double distMm, double cellSizeMm,
                              double alertThresholdMm)
{
    if (lbl)
        lbl->setText(QString::number(distMm, 'f', 1));

    if (!bar)
        return;

    // Clamp so distance > maximum stays pinned at 100% instead of being ignored
    const int clamped = qBound(bar->minimum(), qRound(distMm), bar->maximum());
    bar->setValue(clamped);

    DistBarState state = DistBarState::Normal;
    if (distMm >= alertThresholdMm)
        state = DistBarState::ThresholdExceeded;
    else if (distMm >= cellSizeMm)
        state = DistBarState::CellReached;

    setDistanceBarState(bar, state);
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    // Sync MazeWidget with Maze Size spin box and Manhattan checkbox
    ui->widget_maze->setMazeSize(ui->spin_mazeSize->value());
    ui->widget_maze->setShowManhattan(ui->check_manhattanDistance->isChecked());

    connect(ui->spin_mazeSize, &QSpinBox::valueChanged,
            ui->widget_maze, &MazeWidget::setMazeSize);

    connect(ui->check_manhattanDistance, &QCheckBox::toggled,
            ui->widget_maze, &MazeWidget::setShowManhattan);

    // Optional quick visual test (remove once BLE streaming is connected):
    ui->widget_maze->setWall(0, 0, MazeWidget::WallEast, true);
    ui->widget_maze->setWall(0, 1, MazeWidget::WallEast, true);
    ui->widget_maze->setWall(1, 2, MazeWidget::WallSouth, true);
    ui->widget_maze->setRobotPose(0, 1, MazeWidget::Heading::North);

    if (auto *edit = ui->spin_mazeSize->findChild<QLineEdit *>()) {
        // Make the selection highlight invisible with zero flicker (even at min/max)
        QPalette pal = edit->palette();
        pal.setColor(QPalette::Highlight, Qt::transparent);
        pal.setColor(QPalette::HighlightedText, pal.color(QPalette::Text));
        edit->setPalette(pal);

        // Clear the underlying selection right after Qt's stepBy() finishes
        connect(ui->spin_mazeSize, &QSpinBox::valueChanged, this, [edit](int) {
            QTimer::singleShot(0, edit, &QLineEdit::deselect);
        });
    }

    // Forward velocity gauge: 0 (left) -> 1500 mm/s (right)
    ui->gauge_velForward->setMode(ArcGaugeWidget::Mode::Forward);
    ui->gauge_velForward->setRange(0.0, 1500.0);
    ui->gauge_velForward->setUnit("mm/s");
    ui->gauge_velForward->setDecimals(1);
    ui->gauge_velForward->setAccentColor(QColor("#3b82f6"));

    // Angular velocity gauge: 0 (top center), positive left / negative right
    ui->gauge_velAngular->setMode(ArcGaugeWidget::Mode::Angular);
    ui->gauge_velAngular->setRange(-10.0, 10.0);   // adjust to rad/s or deg/s
    ui->gauge_velAngular->setUnit("rad/s");
    ui->gauge_velAngular->setDecimals(2);
    ui->gauge_velAngular->setAccentColor(QColor("#10b981"));

    // Temporary test values (verify both directions)
    ui->gauge_velForward->setValue(650.0);   // ~43% across from left
    ui->gauge_velAngular->setValue(-8.5);     // sweeps LEFT from top center


    // --- Position: Cell card typography & clean center hairline ---
    ui->verticalLayout_13->setContentsMargins(0, 0, 0, 0);
    ui->verticalLayout_5->setContentsMargins(0, 0, 0, 0);
    ui->horizontalLayout_11->setStretch(0, 1);
    ui->horizontalLayout_11->setStretch(1, 0);
    ui->horizontalLayout_11->setStretch(2, 1);

    // Neutral divider & typography (replace previous slate hexes)
    ui->divider_cell->setStyleSheet("background-color: #2e2e2e; border: none;");
    ui->x_coordinate_lbl->setStyleSheet("font-size: 22px; font-weight: 700; color: #f5f5f5;");
    ui->y_coordinate_lbl->setStyleSheet("font-size: 22px; font-weight: 700; color: #f5f5f5;");
    ui->lbl_x_cor->setStyleSheet("font-size: 10px; font-weight: 600; color: #8c8c8c;");
    ui->lbl_y_cor->setStyleSheet("font-size: 10px; font-weight: 600; color: #8c8c8c;");

    // --- Numeric readout emphasis on Velocities & Traveled Distance ---
    const QString numStyle = "font-size: 15px; font-weight: 600; color: #f5f5f5;";
    for (QLabel *lbl : {ui->lbl_velLeft, ui->lbl_velRight, ui->lbl_distTotal}) {
        lbl->setStyleSheet(numStyle);
    }

    // Monochrome gauges + red overspeed thresholds
    ui->gauge_velForward->setAccentColor(QColor("#e5e5e5"));
    ui->gauge_velForward->setAlertThreshold(1200.0);

    ui->gauge_velAngular->setAccentColor(QColor("#d4d4d4"));
    ui->gauge_velAngular->setAlertThreshold(7.5);

    for (QProgressBar *bar : {ui->bar_sensorL, ui->bar_sensorFL,
                              ui->bar_sensorFR, ui->bar_sensorR}) {
        bar->setRange(0, 250);
        bar->setInvertedAppearance(false);
        bar->setTextVisible(false);
        bar->setFixedWidth(18);
        setSensorWallState(bar, SensorWallState::Clear);
    }

    // Horizontal total distance bar (sleek height, hide empty text slot)
    ui->bar_totalDist->setTextVisible(false);
    ui->bar_totalDist->setFixedHeight(12);
    ui->bar_totalDist->setRange(0, 360);   // e.g., 2 classic cells full scale
    updateDistanceBar(ui->bar_totalDist, ui->lbl_distTotal, 0.0, 180.0, 300.0);

    // Optional quick visual test (uncomment to preview red states right now):
    ui->gauge_velForward->setValue(1350.0);
    ui->bar_sensorL->setValue(200);
    setSensorWallState(ui->bar_sensorL, SensorWallState::Clear);     // grey/white

    ui->bar_sensorFL->setValue(110);
    setSensorWallState(ui->bar_sensorFL, SensorWallState::Detected); // gold

    ui->bar_sensorFR->setValue(40);
    setSensorWallState(ui->bar_sensorFR, SensorWallState::TooClose); // red

    updateDistanceBar(ui->bar_totalDist, ui->lbl_distTotal, 95.0,  180.0, 300.0); // white/grey
    //updateDistanceBar(ui->bar_totalDist, ui->lbl_distTotal, 210.0, 180.0, 300.0); // gold (>= 180 mm)
    //updateDistanceBar(ui->bar_totalDist, ui->lbl_distTotal, 325.0, 180.0, 300.0); // red (>= 300 mm)
}

MainWindow::~MainWindow()
{
    delete ui;
}
