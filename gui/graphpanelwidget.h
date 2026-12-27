#ifndef GRAPHPANELWIDGET_H
#define GRAPHPANELWIDGET_H

#include <QColor>
#include <QHash>
#include <QSet>
#include <QString>
#include <QVector>
#include <QWidget>
#include <QtGlobal>

class QCheckBox;
class QCPGraph;
class QCustomPlot;
class QFrame;
class QLabel;
class QPushButton;
class QToolButton;
class QVBoxLayout;
class TelemetrySchema;
class TelemetrySession;

class GraphPanelWidget : public QWidget
{
    Q_OBJECT

public:
    explicit GraphPanelWidget(const QString &title, QWidget *parent = nullptr);

    QCustomPlot *plot() const { return m_plot; }
    void setTitle(const QString &title);

    void setSchema(const TelemetrySchema *schema);
    void setSession(const TelemetrySession *session);
    void setActiveProfile(quint8 schemaId);
    void setSidebarVisible(bool visible);
    bool isSidebarVisible() const { return m_sidebarVisible; }
    void refreshData();

    QSet<QString> checkedIds() const { return m_checkedIds; }
    quint8 currentProfileId() const { return m_activeProfileId; }

private slots:
    void onClearClicked();
    void onFitClicked();

private:
    struct ChannelEntry {
        QString id;
        QString label;
        QColor color;
        QWidget *row = nullptr;
        QCheckBox *checkbox = nullptr;
    };

    void clearChannelRows();
    void rebuildChannelRows();
    void setChannelChecked(const QString &id, bool checked);
    void syncGraphData(const QString &id);
    void updateActiveSummary();
    void updateLegendVisibility();

    QFrame *m_sidebar = nullptr;
    QFrame *m_collapsedRail = nullptr;
    QToolButton *m_collapseBtn = nullptr;
    QToolButton *m_expandBtn = nullptr;
    QLabel *m_railCountLabel = nullptr;

    QLabel *m_titleLabel = nullptr;
    QLabel *m_activeLabel = nullptr;
    QLabel *m_profileLabel = nullptr;
    QWidget *m_checksContainer = nullptr;
    QVBoxLayout *m_checksLayout = nullptr;
    QPushButton *m_clearBtn = nullptr;
    QPushButton *m_fitBtn = nullptr;
    QCustomPlot *m_plot = nullptr;

    bool m_sidebarVisible = true;
    quint8 m_activeProfileId = 0;
    const TelemetrySchema *m_schema = nullptr;
    const TelemetrySession *m_session = nullptr;
    QVector<ChannelEntry> m_entries;
    QSet<QString> m_checkedIds;
    QHash<QString, QCPGraph *> m_graphs;
};

#endif // GRAPHPANELWIDGET_H
