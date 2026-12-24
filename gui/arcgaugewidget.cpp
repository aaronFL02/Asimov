#include "arcgaugewidget.h"

#include <QPainter>
#include <QPen>
#include <QtGlobal>

ArcGaugeWidget::ArcGaugeWidget(QWidget *parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void ArcGaugeWidget::setMode(Mode mode)
{
    m_mode = mode;
    update();
}

void ArcGaugeWidget::setRange(double minVal, double maxVal)
{
    if (maxVal <= minVal)
        return;
    m_min = minVal;
    m_max = maxVal;
    update();
}

void ArcGaugeWidget::setValue(double value)
{
    if (qFuzzyCompare(m_value, value))
        return;
    m_value = value;
    update();
}

void ArcGaugeWidget::setUnit(const QString &unit)
{
    m_unit = unit;
    update();
}

void ArcGaugeWidget::setDecimals(int decimals)
{
    m_decimals = qBound(0, decimals, 4);
    update();
}

void ArcGaugeWidget::setAccentColor(const QColor &color)
{
    m_accentColor = color;
    update();
}

void ArcGaugeWidget::setAlertThreshold(double threshold)
{
    m_hasAlertThreshold = true;
    m_alertThreshold = threshold;
    update();
}

void ArcGaugeWidget::clearAlertThreshold()
{
    m_hasAlertThreshold = false;
    update();
}

void ArcGaugeWidget::setAlertColor(const QColor &color)
{
    m_alertColor = color;
    update();
}

bool ArcGaugeWidget::isOverspeed() const
{
    if (!m_hasAlertThreshold)
        return false;
    return (m_mode == Mode::Forward)
               ? (m_value > m_alertThreshold)
               : (qAbs(m_value) > m_alertThreshold);
}

QSize ArcGaugeWidget::sizeHint() const
{
    return QSize(180, 115);
}

QSize ArcGaugeWidget::minimumSizeHint() const
{
    return QSize(140, 95);
}

void ArcGaugeWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const double w = width();
    const double h = height();
    const double penWidth = qBound(6.0, qMin(w, h) * 0.09, 14.0);

    // Leave space for pen caps plus small scale labels
    const double marginX = qMax(penWidth * 0.5 + 12.0, 26.0);
    const double marginTop = penWidth * 0.5 + 16.0;
    const double marginBottom = penWidth * 0.5 + 18.0;

    const double r = qMax(14.0, qMin((w - 2.0 * marginX) * 0.5,
                                     h - marginTop - marginBottom));
    const double cx = w * 0.5;
    const double cy = marginTop + r + (h - (marginTop + r + marginBottom)) * 0.5;
    const QRectF arcRect(cx - r, cy - r, 2.0 * r, 2.0 * r);

    const bool overspeed = isOverspeed();
    const QColor activeColor = overspeed ? m_alertColor : m_accentColor;

    // 1. Background semicircle track (left 180° -> top 90° -> right 0°)
    QPen trackPen(QColor(QStringLiteral("#262626")), penWidth, Qt::SolidLine, Qt::RoundCap);
    p.setPen(trackPen);
    p.drawArc(arcRect, 180 * 16, -180 * 16);

    // 2. Active value arc
    QPen valuePen(activeColor, penWidth, Qt::SolidLine, Qt::RoundCap);
    p.setPen(valuePen);

    double maxAbs = qMax(qAbs(m_min), qAbs(m_max));
    if (m_mode == Mode::Forward) {
        const double t = qBound(0.0, (m_value - m_min) / (m_max - m_min), 1.0);
        const int span = -qRound(t * 180.0 * 16.0); // clockwise: left -> right
        if (span != 0)
            p.drawArc(arcRect, 180 * 16, span);
    } else {
        const double t = (maxAbs > 0.0) ? qBound(-1.0, m_value / maxAbs, 1.0) : 0.0;
        const int span = qRound(t * 90.0 * 16.0);   // + left (CCW), - right (CW)
        if (span != 0) {
            p.save();
            // Keep the inner edge straight at 0; outer tip stays rounded
            if (span > 0)
                p.setClipRect(QRectF(0.0, 0.0, cx, h));
            else
                p.setClipRect(QRectF(cx, 0.0, w - cx, h));

            p.drawArc(arcRect, 90 * 16, span);
            p.restore();
        }

        // Zero center tick mark at 12 o'clock (drawn on top of the seam)
        p.setPen(QPen(QColor(QStringLiteral("#f5f5f5")), 2.0));
        p.drawLine(QPointF(cx, cy - r - penWidth * 0.55),
                   QPointF(cx, cy - r + penWidth * 0.55));
    }

    // 3. Large centered live readout + unit inside the arch
    p.setPen(overspeed ? m_alertColor : QColor(QStringLiteral("#f5f5f5")));
    QFont valFont = font();
    valFont.setBold(true);
    valFont.setPixelSize(qBound(12, qRound(r * 0.34), 24));
    p.setFont(valFont);
    p.drawText(QRectF(cx - r * 0.85, cy - r * 0.62, r * 1.70, r * 0.42),
               Qt::AlignCenter,
               QString::number(m_value, 'f', m_decimals));

    p.setPen(QColor(QStringLiteral("#8c8c8c")));
    QFont unitFont = font();
    unitFont.setPixelSize(qBound(9, qRound(r * 0.17), 12));
    p.setFont(unitFont);
    p.drawText(QRectF(cx - r * 0.85, cy - r * 0.22, r * 1.70, r * 0.26),
               Qt::AlignCenter,
               m_unit);

    // 4. Min / zero / max scale labels
    QFont smallFont = font();
    smallFont.setPixelSize(11);
    p.setFont(smallFont);
    const double labelY = cy + penWidth * 0.5 + 2.0;

auto fmtBound = [](double v) {
        return (qAbs(v - qRound64(v)) < 1e-6) ? QString::number(v, 'f', 0)
                                              : QString::number(v, 'f', 1);
    };

    if (m_mode == Mode::Forward) {
        p.drawText(QRectF(cx - r - 26.0, labelY, 52.0, 16.0),
                   Qt::AlignCenter, fmtBound(m_min));
        p.drawText(QRectF(cx + r - 26.0, labelY, 52.0, 16.0),
                   Qt::AlignCenter, fmtBound(m_max));
    } else {
        p.drawText(QRectF(cx - r - 26.0, labelY, 52.0, 16.0),
                   Qt::AlignCenter, QStringLiteral("+") + fmtBound(maxAbs));
        p.drawText(QRectF(cx + r - 26.0, labelY, 52.0, 16.0),
                   Qt::AlignCenter, QStringLiteral("-") + fmtBound(maxAbs));
        p.drawText(QRectF(cx - 16.0, cy - r - penWidth * 0.5 - 16.0, 32.0, 14.0),
                   Qt::AlignCenter, QStringLiteral("0"));
    }
}
