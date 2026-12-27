#include "segmentedtoggle.h"

#include <QColor>
#include <QEasingCurve>
#include <QEnterEvent>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPropertyAnimation>
#include <QRectF>
#include <QtGlobal>

namespace {

QColor lerpColor(const QColor &a, const QColor &b, qreal t)
{
    const qreal c = qBound<qreal>(0.0, t, 1.0);
    return QColor(
        qRound(a.red()   + (b.red()   - a.red())   * c),
        qRound(a.green() + (b.green() - a.green()) * c),
        qRound(a.blue()  + (b.blue()  - a.blue())  * c)
        );
}

} // namespace

SegmentedToggle::SegmentedToggle(QWidget *parent)
    : QWidget(parent)
{
    setCursor(Qt::PointingHandCursor);
    setMouseTracking(true);
    setFocusPolicy(Qt::TabFocus);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    m_anim = new QPropertyAnimation(this, "knobPos", this);
    m_anim->setDuration(160);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
}

void SegmentedToggle::setLabels(const QString &leftText, const QString &rightText)
{
    m_leftText = leftText;
    m_rightText = rightText;
    updateGeometry();
    update();
}

void SegmentedToggle::setKnobPos(qreal pos)
{
    const qreal clamped = qBound<qreal>(0.0, pos, 1.0);
    if (qFuzzyCompare(m_knobPos, clamped))
        return;
    m_knobPos = clamped;
    update();
}

void SegmentedToggle::setCurrentIndex(int index, bool animate)
{
    const int target = (index <= 0) ? 0 : 1;
    const bool changed = (m_currentIndex != target);
    m_currentIndex = target;

    const qreal targetPos = static_cast<qreal>(target);
    m_anim->stop();

    if (animate && isVisible()) {
        m_anim->setStartValue(m_knobPos);
        m_anim->setEndValue(targetPos);
        m_anim->start();
    } else {
        setKnobPos(targetPos);
    }

    if (changed)
        emit currentIndexChanged(target);
}

QSize SegmentedToggle::sizeHint() const
{
    QFont f = font();
    f.setWeight(QFont::DemiBold);
    const QFontMetrics fm(f);
    const int maxTextW = qMax(fm.horizontalAdvance(m_leftText),
                              fm.horizontalAdvance(m_rightText));
    const int segW = qMax(88, maxTextW + 28);
    return QSize(segW * 2 + 6, 32);
}

QSize SegmentedToggle::minimumSizeHint() const
{
    return sizeHint();
}

void SegmentedToggle::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF track = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    const qreal trackRadius = track.height() * 0.5;

    // 1. Recessed pill track
    const QColor borderCol = m_hovered ? QColor(0x4a, 0x4a, 0x4a)
                                       : QColor(0x2e, 0x2e, 0x2e);
    p.setPen(QPen(borderCol, 1.0));
    p.setBrush(QColor(0x14, 0x14, 0x14));
    p.drawRoundedRect(track, trackRadius, trackRadius);

    // 2. Sliding monochrome thumb
    const qreal inset = 3.0;
    const qreal innerW = track.width() - 2.0 * inset;
    const qreal segW = innerW * 0.5;
    const qreal pillH = track.height() - 2.0 * inset;
    const qreal pillX = track.left() + inset + m_knobPos * segW;
    const QRectF pillRect(pillX, track.top() + inset, segW, pillH);

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0xf2, 0xf2, 0xf2));
    p.drawRoundedRect(pillRect, pillH * 0.5, pillH * 0.5);

    // 3. Labels (smoothly blend between muted grey and dark active text)
    QFont f = font();
    f.setWeight(QFont::DemiBold);
    p.setFont(f);

    const QColor activeText(0x0a, 0x0a, 0x0a);
    const QColor inactiveLeft  = (m_hoveredSide == 0 && m_currentIndex != 0)
                                    ? QColor(0xd4, 0xd4, 0xd4)
                                    : QColor(0x8c, 0x8c, 0x8c);
    const QColor inactiveRight = (m_hoveredSide == 1 && m_currentIndex != 1)
                                     ? QColor(0xd4, 0xd4, 0xd4)
                                     : QColor(0x8c, 0x8c, 0x8c);

    const QRectF leftRect(track.left() + inset, track.top() + inset, segW, pillH);
    const QRectF rightRect(leftRect.right(), track.top() + inset, segW, pillH);

    p.setPen(lerpColor(activeText, inactiveLeft, m_knobPos));
    p.drawText(leftRect, Qt::AlignCenter, m_leftText);

    p.setPen(lerpColor(inactiveRight, activeText, m_knobPos));
    p.drawText(rightRect, Qt::AlignCenter, m_rightText);
}

void SegmentedToggle::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }

    if (m_flipOnAnyClick) {
        setCurrentIndex(m_currentIndex == 0 ? 1 : 0, true);
    } else {
        const int clicked = (event->position().x() < width() * 0.5) ? 0 : 1;
        setCurrentIndex(clicked, true);
    }
    event->accept();
}

void SegmentedToggle::mouseMoveEvent(QMouseEvent *event)
{
    const int side = (event->position().x() < width() * 0.5) ? 0 : 1;
    if (side != m_hoveredSide) {
        m_hoveredSide = side;
        update();
    }
    QWidget::mouseMoveEvent(event);
}

void SegmentedToggle::enterEvent(QEnterEvent *event)
{
    m_hovered = true;
    update();
    QWidget::enterEvent(event);
}

void SegmentedToggle::leaveEvent(QEvent *event)
{
    m_hovered = false;
    m_hoveredSide = -1;
    update();
    QWidget::leaveEvent(event);
}

void SegmentedToggle::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Left) {
        setCurrentIndex(0, true);
        event->accept();
    } else if (event->key() == Qt::Key_Right) {
        setCurrentIndex(1, true);
        event->accept();
    } else if (event->key() == Qt::Key_Space || event->key() == Qt::Key_Return) {
        setCurrentIndex(m_currentIndex == 0 ? 1 : 0, true);
        event->accept();
    } else {
        QWidget::keyPressEvent(event);
    }
}
