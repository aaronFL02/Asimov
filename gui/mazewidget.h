#ifndef MAZEWIDGET_H
#define MAZEWIDGET_H

#include <QPoint>
#include <QVector>
#include <QWidget>

class MazeWidget : public QWidget
{
    Q_OBJECT

public:
    enum WallBit : quint8 {
        WallNone  = 0,
        WallNorth = 1 << 0, // 0x01 (+Y)
        WallEast  = 1 << 1, // 0x02 (+X)
        WallSouth = 1 << 2, // 0x04 (-Y)
        WallWest  = 1 << 3  // 0x08 (-X)
    };

    enum class Heading {
        North = 0, // Up (+Y)
        East  = 1, // Right (+X)
        South = 2, // Down (-Y)
        West  = 3  // Left (-X)
    };

    explicit MazeWidget(QWidget *parent = nullptr);

    // Pose & state
    void setRobotPose(int x, int y, Heading heading);
    void setCellVisited(int x, int y, bool visited);
    void setGoalCells(const QVector<QPoint> &goals);
    void setDefaultCenterGoals();

    // Walls (bitmask uses WallNorth | WallEast | WallSouth | WallWest)
    void setWall(int x, int y, WallBit wall, bool present, bool mirror = true);
    void setCellWalls(int x, int y, quint8 mask, bool mirror = true);
    void clearInteriorWalls();
    void resetMaze();

    // Distance overlay (when no interior walls exist, BFS equals pure Manhattan)
    void setUseWallsForDistances(bool useWalls);
    void setCellDistance(int x, int y, int dist);
    void recomputeDistances();

    int mazeSize() const { return m_size; }
    bool showManhattan() const { return m_showManhattan; }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

public slots:
    void setMazeSize(int size);
    void setShowManhattan(bool show);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    bool inBounds(int x, int y) const;
    int index(int x, int y) const { return y * m_size + x; }
    void applyOuterWalls();
    bool isGoalCell(int x, int y) const;
    bool hasAnyWallAtCorner(int vx, int vy) const;

    int m_size = 10;
    int m_robotX = 0;
    int m_robotY = 0;
    Heading m_robotHeading = Heading::North;
    bool m_showManhattan = false;
    bool m_useWallsForDistances = true;

    QVector<quint8> m_walls;
    QVector<bool> m_visited;
    QVector<int> m_distances;
    QVector<QPoint> m_goalCells;
};

#endif // MAZEWIDGET_H
