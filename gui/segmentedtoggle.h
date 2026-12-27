#ifndef SEGMENTEDTOGGLE_H
#define SEGMENTEDTOGGLE_H

#include <QString>
#include <QWidget>

class QPropertyAnimation;

class SegmentedToggle : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal knobPos READ knobPos WRITE setKnobPos)

public:
    explicit SegmentedToggle(QWidget *parent = nullptr);

    void setLabels(const QString &leftText, const QString &rightText);
    void setFlipOnAnyClick(bool flip) { m_flipOnAnyClick = flip; }

    int currentIndex() const { return m_currentIndex; }
    qreal knobPos() const { return m_knobPos; }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

public slots:
    void setCurrentIndex(int index, bool animate = true);
    void setKnobPos(qreal pos);

signals:
    void currentIndexChanged(int index);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    QString m_leftText = QStringLiteral("Raw Data");
    QString m_rightText = QStringLiteral("Graphs");

    int m_currentIndex = 0;      // 0 = left, 1 = right
    qreal m_knobPos = 0.0;       // 0.0 -> 1.0 animated position
    bool m_hovered = false;
    int m_hoveredSide = -1;
    bool m_flipOnAnyClick = false;

    QPropertyAnimation *m_anim = nullptr;
};

#endif // SEGMENTEDTOGGLE_H
