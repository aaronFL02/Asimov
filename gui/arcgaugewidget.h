#ifndef ARCGAUGEWIDGET_H
#define ARCGAUGEWIDGET_H

#include <QColor>
#include <QString>
#include <QWidget>

class ArcGaugeWidget : public QWidget
{
    Q_OBJECT

public:
    enum class Mode {
        Forward, // 0 on left -> max on right
        Angular  // 0 at top center -> positive left, negative right
    };

    explicit ArcGaugeWidget(QWidget *parent = nullptr);

    void setMode(Mode mode);
    void setRange(double minVal, double maxVal);
    void setValue(double value);
    void setUnit(const QString &unit);
    void setDecimals(int decimals);
    void setAccentColor(const QColor &color);

    // Overspeed alert (Forward: value > threshold; Angular: |value| > threshold)
    void setAlertThreshold(double threshold);
    void clearAlertThreshold();
    void setAlertColor(const QColor &color);
    bool isOverspeed() const;

    double value() const { return m_value; }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    Mode m_mode = Mode::Forward;
    double m_min = 0.0;
    double m_max = 1000.0;
    double m_value = 0.0;
    int m_decimals = 1;
    QString m_unit = QStringLiteral("mm/s");
    QColor m_accentColor = QColor(QStringLiteral("#e5e5e5"));

    bool m_hasAlertThreshold = false;
    double m_alertThreshold = 0.0;
    QColor m_alertColor = QColor(QStringLiteral("#ef4444"));
};

#endif // ARCGAUGEWIDGET_H
