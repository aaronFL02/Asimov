#include "mazewidget.h"

#include <QFont>
#include <QPainter>
#include <QPen>
#include <QPolygonF>
#include <QQueue>
#include <QtGlobal>

namespace {

struct DirStep {
    int dx;
    int dy;
    MazeWidget::WallBit wall;
    MazeWidget::WallBit oppWall;
};

constexpr DirStep kDirs[4] = {
    { 0,  1, MazeWidget::WallNorth, MazeWidget::WallSouth },
    { 1,  0, MazeWidget::WallEast,  MazeWidget::WallWest  },
    { 0, -1, MazeWidget::WallSouth, MazeWidget::WallNorth },
    {-1,  0, MazeWidget::WallWest,  MazeWidget::WallEast  }
};

MazeWidget::WallBit oppositeWall(MazeWidget::WallBit w)
{
    switch (w) {
    case MazeWidget::WallNorth: return MazeWidget::WallSouth;
    case MazeWidget::WallEast:  return MazeWidget::WallWest;
    case MazeWidget::WallSouth: return MazeWidget::WallNorth;
    case MazeWidget::WallWest:  return MazeWidget::WallEast;
    default:                    return MazeWidget::WallNone;
    }
}

void wallNeighborOffset(MazeWidget::WallBit w, int &dx, int &dy)
{
    dx = 0;
    dy = 0;
    switch (w) {
    case MazeWidget::WallNorth: dy =  1; break;
    case MazeWidget::WallEast:  dx =  1; break;
    case MazeWidget::WallSouth: dy = -1; break;
    case MazeWidget::WallWest:  dx = -1; break;
    default: break;
    }
}

} // namespace

MazeWidget::MazeWidget(QWidget *parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMazeSize(m_size);
}

QSize MazeWidget::sizeHint() const
{
    return QSize(560, 560);
}

QSize MazeWidget::minimumSizeHint() const
{
    return QSize(320, 320);
}

bool MazeWidget::inBounds(int x, int y) const
{
    return x >= 0 && x < m_size && y >= 0 && y < m_size;
}

void MazeWidget::setMazeSize(int size)
{
    const int clamped = qBound(4, size, 32);
    m_size = clamped;
    const int total = m_size * m_size;

    m_walls.assign(total, WallNone);
    m_visited.assign(total, false);
    m_distances.assign(total, -1);

    m_robotX = 0;
    m_robotY = 0;
    m_robotHeading = Heading::North;
    m_visited[index(0, 0)] = true;

    applyOuterWalls();
    setDefaultCenterGoals();
    recomputeDistances();
    update();
}

void MazeWidget::resetMaze()
{
    setMazeSize(m_size);
}

void MazeWidget::clearInteriorWalls()
{
    m_walls.fill(WallNone);
    applyOuterWalls();
    recomputeDistances();
    update();
}

void MazeWidget::applyOuterWalls()
{
    for (int i = 0; i < m_size; ++i) {
        m_walls[index(i, 0)]          |= WallSouth;
        m_walls[index(i, m_size - 1)] |= WallNorth;
        m_walls[index(0, i)]          |= WallWest;
        m_walls[index(m_size - 1, i)] |= WallEast;
    }
}

void MazeWidget::setDefaultCenterGoals()
{
    m_goalCells.clear();
    const int mid = m_size / 2;

    if (m_size % 2 == 0) {
        // Standard 2x2 center goal for even mazes (e.g., 10x10, 16x16, 32x32)
        m_goalCells = {
            QPoint(mid - 1, mid - 1),
            QPoint(mid,     mid - 1),
            QPoint(mid - 1, mid),
            QPoint(mid,     mid)
        };
    } else {
        // 1x1 center goal for odd mazes (e.g., 5x5, 9x9)
        m_goalCells = { QPoint(mid, mid) };
    }
}

void MazeWidget::setGoalCells(const QVector<QPoint> &goals)
{
    m_goalCells.clear();
    for (const QPoint &pt : goals) {
        if (inBounds(pt.x(), pt.y()))
            m_goalCells.append(pt);
    }
    recomputeDistances();
    update();
}

bool MazeWidget::isGoalCell(int x, int y) const
{
    return m_goalCells.contains(QPoint(x, y));
}

void MazeWidget::setRobotPose(int x, int y, Heading heading)
{
    if (!inBounds(x, y))
        return;
    m_robotX = x;
    m_robotY = y;
    m_robotHeading = heading;
    m_visited[index(x, y)] = true;
    update();
}

void MazeWidget::setCellVisited(int x, int y, bool visited)
{
    if (!inBounds(x, y))
        return;
    m_visited[index(x, y)] = visited;
    update();
}

void MazeWidget::setWall(int x, int y, WallBit wall, bool present, bool mirror)
{
    if (!inBounds(x, y) || wall == WallNone)
        return;

    const int i = index(x, y);
    if (present)
        m_walls[i] |= wall;
    else
        m_walls[i] &= static_cast<quint8>(~wall);

    if (mirror) {
        int dx = 0, dy = 0;
        wallNeighborOffset(wall, dx, dy);
        const int nx = x + dx;
        const int ny = y + dy;
        if (inBounds(nx, ny)) {
            const WallBit opp = oppositeWall(wall);
            const int ni = index(nx, ny);
            if (present)
                m_walls[ni] |= opp;
            else
                m_walls[ni] &= static_cast<quint8>(~opp);
        }
    }

    recomputeDistances();
    update();
}

void MazeWidget::setCellWalls(int x, int y, quint8 mask, bool mirror)
{
    if (!inBounds(x, y))
        return;

    for (const DirStep &d : kDirs) {
        const bool present = (mask & d.wall) != 0;
        const int i = index(x, y);
        if (present)
            m_walls[i] |= d.wall;
        else
            m_walls[i] &= static_cast<quint8>(~d.wall);

        if (mirror) {
            const int nx = x + d.dx;
            const int ny = y + d.dy;
            if (inBounds(nx, ny)) {
                const int ni = index(nx, ny);
                if (present)
                    m_walls[ni] |= d.oppWall;
                else
                    m_walls[ni] &= static_cast<quint8>(~d.oppWall);
            }
        }
    }

    applyOuterWalls();
    recomputeDistances();
    update();
}

void MazeWidget::setShowManhattan(bool show)
{
    if (m_showManhattan == show)
        return;
    m_showManhattan = show;
    update();
}

void MazeWidget::setUseWallsForDistances(bool useWalls)
{
    if (m_useWallsForDistances == useWalls)
        return;
    m_useWallsForDistances = useWalls;
    recomputeDistances();
    update();
}

void MazeWidget::setCellDistance(int x, int y, int dist)
{
    if (!inBounds(x, y))
        return;
    m_distances[index(x, y)] = dist;
    update();
}

void MazeWidget::recomputeDistances()
{
    m_distances.fill(-1);
    if (m_goalCells.isEmpty())
        return;

    if (!m_useWallsForDistances) {
        // Pure geometric Manhattan distance to nearest goal cell
        for (int y = 0; y < m_size; ++y) {
            for (int x = 0; x < m_size; ++x) {
                int best = m_size * 2;
                for (const QPoint &g : m_goalCells) {
                    const int d = qAbs(x - g.x()) + qAbs(y - g.y());
                    if (d < best)
                        best = d;
                }
                m_distances[index(x, y)] = best;
            }
        }
        return;
    }

    // Flood-fill BFS from goal cells respecting known walls
    QQueue<QPoint> q;
    for (const QPoint &g : m_goalCells) {
        if (!inBounds(g.x(), g.y()))
            continue;
        const int gi = index(g.x(), g.y());
        if (m_distances[gi] != 0) {
            m_distances[gi] = 0;
            q.enqueue(g);
        }
    }

    while (!q.isEmpty()) {
        const QPoint cur = q.dequeue();
        const int curIdx = index(cur.x(), cur.y());
        const int curDist = m_distances[curIdx];

        for (const DirStep &d : kDirs) {
            const int nx = cur.x() + d.dx;
            const int ny = cur.y() + d.dy;
            if (!inBounds(nx, ny))
                continue;
            const int nIdx = index(nx, ny);
            if ((m_walls[curIdx] & d.wall) || (m_walls[nIdx] & d.oppWall))
                continue;
            if (m_distances[nIdx] != -1)
                continue;

            m_distances[nIdx] = curDist + 1;
            q.enqueue(QPoint(nx, ny));
        }
    }
}

bool MazeWidget::hasAnyWallAtCorner(int vx, int vy) const
{
    // Corner (vx, vy) sits at the bottom-left of cell (vx, vy)
    if (inBounds(vx, vy) && (m_walls[index(vx, vy)] & (WallSouth | WallWest)))
        return true;
    if (inBounds(vx - 1, vy) && (m_walls[index(vx - 1, vy)] & (WallSouth | WallEast)))
        return true;
    if (inBounds(vx, vy - 1) && (m_walls[index(vx, vy - 1)] & (WallNorth | WallWest)))
        return true;
    if (inBounds(vx - 1, vy - 1) && (m_walls[index(vx - 1, vy - 1)] & (WallNorth | WallEast)))
        return true;
    return false;
}

void MazeWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    // 1. Card backdrop matching the monochrome dashboard
    const QRectF panelRect = rect().adjusted(0.5, 0.5, -0.5, -0.5);
    p.setPen(QPen(QColor(0x26, 0x26, 0x26), 1.0));
    p.setBrush(QColor(0x0d, 0x0d, 0x0d));
    p.drawRoundedRect(panelRect, 10.0, 10.0);

    // 2. Fit the largest perfect square inside the widget
    const int outerPad = 14;
    const int approxCell = qMin(width() - 2 * outerPad,
                                height() - 2 * outerPad) / m_size;
    const int coordMargin = (approxCell >= 22) ? 20 : 0;

    const int availW = width() - 2 * outerPad - coordMargin;
    const int availH = height() - 2 * outerPad - coordMargin;
    const int boardSide = qMax(0, qMin(availW, availH));
    if (boardSide < m_size * 4)
        return;

    const double cellSize = static_cast<double>(boardSide) / m_size;
    const double totalW = boardSide + coordMargin;
    const double totalH = boardSide + coordMargin;
    const double originX = (width() - totalW) * 0.5 + coordMargin;
    const double originY = (height() - totalH) * 0.5;

    auto cellRect = [&](int x, int y) {
        // Classic Micromouse coordinates: (0,0) bottom-left, +X East, +Y North
        const double px = originX + x * cellSize;
        const double py = originY + (m_size - 1 - y) * cellSize;
        return QRectF(px, py, cellSize, cellSize);
    };

    // 3. Draw cell fills (unvisited, visited, goal squares, robot cell)
    p.setPen(Qt::NoPen);
    for (int y = 0; y < m_size; ++y) {
        for (int x = 0; x < m_size; ++x) {
            const QRectF r = cellRect(x, y);
            const bool goal = isGoalCell(x, y);
            const bool visited = m_visited[index(x, y)];
            const bool isRobot = (x == m_robotX && y == m_robotY);

            if (goal) {
                p.setBrush(QColor(196, 154, 60, 44)); // spacecraft gold tint
                p.drawRect(r);

                p.setPen(QPen(QColor(196, 154, 60, 120), 1.0));
                p.setBrush(Qt::NoBrush);
                const double inset = qBound(2.0, cellSize * 0.08, 4.0);
                p.drawRect(r.adjusted(inset, inset, -inset, -inset));
                p.setPen(Qt::NoPen);
            } else if (visited) {
                p.setBrush(QColor(0x1a, 0x1a, 0x1a));
                p.drawRect(r);
            } else {
                p.setBrush(QColor(0x11, 0x11, 0x11));
                p.drawRect(r);
            }

            if (isRobot) {
                p.setBrush(QColor(255, 255, 255, 20));
                p.drawRect(r);
            }
        }
    }

    // 4. Subtle internal grid lines
    p.setPen(QPen(QColor(0x22, 0x22, 0x22), 1.0));
    for (int i = 0; i <= m_size; ++i) {
        const double x = originX + i * cellSize;
        const double y = originY + i * cellSize;
        p.drawLine(QPointF(x, originY), QPointF(x, originY + boardSide));
        p.drawLine(QPointF(originX, y), QPointF(originX + boardSide, y));
    }

    // 5. Coordinate indices along bottom (X) and left (Y) edges
    if (coordMargin > 0) {
        QFont coordFont = font();
        coordFont.setPixelSize(qBound(9, qRound(cellSize * 0.22), 11));
        p.setFont(coordFont);
        p.setPen(QColor(0x66, 0x66, 0x66));

        for (int i = 0; i < m_size; ++i) {
            // X labels along bottom
            const QRectF xRect(originX + i * cellSize,
                               originY + boardSide + 3.0,
                               cellSize, coordMargin - 3.0);
            p.drawText(xRect, Qt::AlignCenter, QString::number(i));

            // Y labels along left (0 at bottom, N-1 at top)
            const QRectF yRect(originX - coordMargin,
                               originY + (m_size - 1 - i) * cellSize,
                               coordMargin - 4.0, cellSize);
            p.drawText(yRect, Qt::AlignRight | Qt::AlignVCenter, QString::number(i));
        }
    }

    // 6. Optional Manhattan / flood-fill distance numbers
    if (m_showManhattan && cellSize >= 12.0) {
        QFont distFont = font();
        distFont.setWeight(QFont::DemiBold);
        distFont.setPixelSize(qBound(7, qRound(cellSize * 0.30), 18));

        QFont cornerFont = distFont;
        cornerFont.setPixelSize(qBound(7, qRound(cellSize * 0.20), 11));

        for (int y = 0; y < m_size; ++y) {
            for (int x = 0; x < m_size; ++x) {
                const int d = m_distances[index(x, y)];
                const QString text = (d >= 0) ? QString::number(d) : QStringLiteral("—");
                const QRectF r = cellRect(x, y);
                const bool goal = isGoalCell(x, y);
                const bool isRobot = (x == m_robotX && y == m_robotY);

                p.setPen(goal ? QColor(0xe8, 0xcb, 0x7a)
                              : (d >= 0 ? QColor(0x8c, 0x8c, 0x8c)
                                        : QColor(0x40, 0x40, 0x40)));

                if (isRobot) {
                    // Keep the robot chevron crisp; tuck distance into top-left when space allows
                    if (cellSize >= 28.0) {
                        p.setFont(cornerFont);
                        p.drawText(r.adjusted(4.0, 2.0, -2.0, -2.0),
                                   Qt::AlignLeft | Qt::AlignTop, text);
                    }
                } else {
                    p.setFont(distFont);
                    p.drawText(r, Qt::AlignCenter, text);
                }
            }
        }
    }

    // 7. Walls (crisp bright monochrome lines)
    const double wallWidth = qBound(2.0, cellSize * 0.085, 4.5);
    p.setPen(QPen(QColor(0xf2, 0xf2, 0xf2),
                  wallWidth, Qt::SolidLine, Qt::SquareCap));

    for (int y = 0; y < m_size; ++y) {
        for (int x = 0; x < m_size; ++x) {
            const quint8 w = m_walls[index(x, y)];
            if (w == WallNone)
                continue;

            const QRectF r = cellRect(x, y);
            if (w & WallNorth)
                p.drawLine(r.topLeft(), r.topRight());
            if (w & WallEast)
                p.drawLine(r.topRight(), r.bottomRight());
            if (w & WallSouth)
                p.drawLine(r.bottomLeft(), r.bottomRight());
            if (w & WallWest)
                p.drawLine(r.topLeft(), r.bottomLeft());
        }
    }

    // 8. Corner pegs (authentic Micromouse posts)
    const double pegSmall = qBound(2.0, wallWidth * 0.85, 4.0);
    const double pegWall  = qBound(3.0, wallWidth + 1.5, 6.5);
    p.setPen(Qt::NoPen);

    for (int vy = 0; vy <= m_size; ++vy) {
        for (int vx = 0; vx <= m_size; ++vx) {
            const double px = originX + vx * cellSize;
            const double py = originY + (m_size - vy) * cellSize;
            const bool active = hasAnyWallAtCorner(vx, vy);
            const double s = active ? pegWall : pegSmall;

            p.setBrush(active ? QColor(0xf5, 0xf5, 0xf5)
                              : QColor(0x30, 0x30, 0x30));
            p.drawRect(QRectF(px - s * 0.5, py - s * 0.5, s, s));
        }
    }

    // 9. Robot marker (stealth directional chevron)
    const QRectF robotRect = cellRect(m_robotX, m_robotY);
    const QPointF center = robotRect.center();
    const double s = qBound(5.0, cellSize * 0.30, 22.0);

    double angleDeg = 0.0;
    switch (m_robotHeading) {
    case Heading::North: angleDeg =   0.0; break;
    case Heading::East:  angleDeg =  90.0; break;
    case Heading::South: angleDeg = 180.0; break;
    case Heading::West:  angleDeg = 270.0; break;
    }

    QPolygonF chevron;
    chevron << QPointF(0.0, -s)
            << QPointF(s * 0.72, s * 0.75)
            << QPointF(0.0, s * 0.34)
            << QPointF(-s * 0.72, s * 0.75);

    p.save();
    p.translate(center);
    p.rotate(angleDeg);
    p.setPen(QPen(QColor(0x0a, 0x0a, 0x0a), qBound(1.0, cellSize * 0.03, 2.0),
                  Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(QColor(0xff, 0xff, 0xff));
    p.drawPolygon(chevron);
    p.restore();
}
