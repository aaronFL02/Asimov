#include "graphpanelwidget.h"

#include "telemetryschema.h"
#include "telemetrysession.h"

#include <QCheckBox>
#include <QColor>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPen>
#include <QPushButton>
#include <QScrollArea>
#include <QStringList>
#include <QToolButton>
#include <QVBoxLayout>
#include <qcustomplot.h>

namespace {

QString railButtonStyle()
{
    return QStringLiteral(
        "QToolButton { background-color: transparent; border: 1px solid transparent; "
        "border-radius: 4px; color: #a3a3a3; font-size: 14px; font-weight: 700; padding: 0px; }"
        "QToolButton:hover { background-color: #242424; border-color: #3a3a3a; color: #ffffff; }"
        );
}

} // namespace

GraphPanelWidget::GraphPanelWidget(const QString &title, QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(170);

    auto *rootLayout = new QHBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(6);

    // --- Collapsed 24 px left rail (shown when sidebar is hidden) ---
    m_collapsedRail = new QFrame(this);
    m_collapsedRail->setFixedWidth(24);
    m_collapsedRail->setObjectName(QStringLiteral("graphCollapsedRail"));
    m_collapsedRail->setStyleSheet(QStringLiteral(
        "QFrame#graphCollapsedRail { background-color: #111111; border: 1px solid #262626; border-radius: 6px; }"
        ));

    auto *railLayout = new QVBoxLayout(m_collapsedRail);
    railLayout->setContentsMargins(2, 4, 2, 4);
    railLayout->setSpacing(4);

    m_expandBtn = new QToolButton(m_collapsedRail);
    m_expandBtn->setText(QStringLiteral("»"));
    m_expandBtn->setToolTip(QStringLiteral("Show channel list"));
    m_expandBtn->setFixedSize(20, 22);
    m_expandBtn->setStyleSheet(railButtonStyle());
    connect(m_expandBtn, &QToolButton::clicked, this, [this]() {
        setSidebarVisible(true);
    });

    m_railCountLabel = new QLabel(QStringLiteral("0"), m_collapsedRail);
    m_railCountLabel->setAlignment(Qt::AlignCenter);
    m_railCountLabel->setStyleSheet(QStringLiteral(
        "color: #d4d4d4; font-size: 10px; font-weight: 700;"
        ));
    m_railCountLabel->setVisible(false);

    railLayout->addWidget(m_expandBtn, 0, Qt::AlignHCenter);
    railLayout->addWidget(m_railCountLabel, 0, Qt::AlignHCenter);
    railLayout->addStretch(1);
    m_collapsedRail->setVisible(false);

    rootLayout->addWidget(m_collapsedRail);

    // --- Expanded left sidebar: title, active profile badge, checkboxes ---
    m_sidebar = new QFrame(this);
    m_sidebar->setFixedWidth(215);
    m_sidebar->setObjectName(QStringLiteral("graphSidebar"));
    m_sidebar->setStyleSheet(QStringLiteral(
        "QFrame#graphSidebar { background-color: #111111; border: 1px solid #262626; border-radius: 6px; }"
        ));

    auto *sideLayout = new QVBoxLayout(m_sidebar);
    sideLayout->setContentsMargins(8, 6, 8, 6);
    sideLayout->setSpacing(6);

    auto *headerRow = new QHBoxLayout();
    headerRow->setContentsMargins(0, 0, 0, 0);
    headerRow->setSpacing(4);

    m_titleLabel = new QLabel(title, m_sidebar);
    m_titleLabel->setStyleSheet(QStringLiteral(
        "color: #f2f2f2; font-size: 11px; font-weight: 700;"
        ));

    m_activeLabel = new QLabel(QStringLiteral("0 active"), m_sidebar);
    m_activeLabel->setStyleSheet(QStringLiteral(
        "color: #8c8c8c; font-size: 10px; font-weight: 600;"
        ));

    m_collapseBtn = new QToolButton(m_sidebar);
    m_collapseBtn->setText(QStringLiteral("«"));
    m_collapseBtn->setToolTip(QStringLiteral("Hide channel list"));
    m_collapseBtn->setFixedSize(20, 20);
    m_collapseBtn->setStyleSheet(railButtonStyle());
    connect(m_collapseBtn, &QToolButton::clicked, this, [this]() {
        setSidebarVisible(false);
    });

    headerRow->addWidget(m_titleLabel);
    headerRow->addStretch(1);
    headerRow->addWidget(m_activeLabel);
    headerRow->addWidget(m_collapseBtn);
    sideLayout->addLayout(headerRow);

    // Read-only badge synced from the top-bar comboBox_schema
    m_profileLabel = new QLabel(QStringLiteral("No profile"), m_sidebar);
    m_profileLabel->setStyleSheet(QStringLiteral(
        "background-color: #191919; border: 1px solid #262626; border-radius: 4px; "
        "color: #a3a3a3; font-size: 10px; font-weight: 600; padding: 3px 6px;"
        ));
    sideLayout->addWidget(m_profileLabel);

    // Scrollable checkbox list
    auto *scrollArea = new QScrollArea(m_sidebar);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scrollArea->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; }"));

    m_checksContainer = new QWidget(scrollArea);
    m_checksContainer->setStyleSheet(QStringLiteral("background: transparent;"));
    m_checksLayout = new QVBoxLayout(m_checksContainer);
    m_checksLayout->setContentsMargins(2, 2, 2, 2);
    m_checksLayout->setSpacing(4);
    m_checksLayout->addStretch(1);

    scrollArea->setWidget(m_checksContainer);
    sideLayout->addWidget(scrollArea, 1);

    // Bottom quick buttons
    auto *btnRow = new QHBoxLayout();
    btnRow->setContentsMargins(0, 0, 0, 0);
    btnRow->setSpacing(4);

    m_clearBtn = new QPushButton(QStringLiteral("Clear"), m_sidebar);
    m_fitBtn = new QPushButton(QStringLiteral("Fit"), m_sidebar);
    m_clearBtn->setStyleSheet(QStringLiteral("padding: 3px 8px; font-size: 10px;"));
    m_fitBtn->setStyleSheet(QStringLiteral("padding: 3px 8px; font-size: 10px;"));

    connect(m_clearBtn, &QPushButton::clicked, this, &GraphPanelWidget::onClearClicked);
    connect(m_fitBtn, &QPushButton::clicked, this, &GraphPanelWidget::onFitClicked);

    btnRow->addWidget(m_clearBtn);
    btnRow->addWidget(m_fitBtn);
    sideLayout->addLayout(btnRow);

    rootLayout->addWidget(m_sidebar);

    // --- Right: NeoQCP plot ---
    m_plot = new QCustomPlot(this);
    m_plot->setTheme(QCPTheme::dark(m_plot));
    m_plot->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom);
    m_plot->xAxis->setLabel(QStringLiteral("Time (s)"));
    m_plot->yAxis->setLabel(QStringLiteral("Value"));
    m_plot->xAxis->setRange(0.0, 10.0);
    m_plot->yAxis->setRange(0.0, 100.0);

    m_plot->legend->setVisible(false);
    m_plot->legend->setBrush(QColor(0x14, 0x14, 0x14, 215));
    m_plot->legend->setBorderPen(QPen(QColor(0x2e, 0x2e, 0x2e), 1.0));
    m_plot->legend->setTextColor(QColor(0xe5, 0xe5, 0xe5));

    m_plot->replot();
    rootLayout->addWidget(m_plot, 1);
}

void GraphPanelWidget::setTitle(const QString &title)
{
    if (m_titleLabel)
        m_titleLabel->setText(title);
}

void GraphPanelWidget::setSidebarVisible(bool visible)
{
    m_sidebarVisible = visible;
    if (m_sidebar)
        m_sidebar->setVisible(visible);
    if (m_collapsedRail)
        m_collapsedRail->setVisible(!visible);
    updateActiveSummary();
}

void GraphPanelWidget::setSchema(const TelemetrySchema *schema)
{
    m_schema = schema;

    if (m_schema && !m_schema->profiles().isEmpty()) {
        if (!m_schema->findProfile(m_activeProfileId))
            m_activeProfileId = m_schema->profiles().first().schemaId;
    } else {
        m_activeProfileId = 0;
    }

    rebuildChannelRows();
}

void GraphPanelWidget::setActiveProfile(quint8 schemaId)
{
    if (m_activeProfileId == schemaId)
        return;

    m_activeProfileId = schemaId;
    rebuildChannelRows();
}

void GraphPanelWidget::clearChannelRows()
{
    for (const auto &entry : m_entries) {
        if (entry.row) {
            m_checksLayout->removeWidget(entry.row);
            delete entry.row;
        }
    }
    m_entries.clear();
}

void GraphPanelWidget::rebuildChannelRows()
{
    clearChannelRows();

    QVector<const ChannelDef *> profileChannels;
    if (m_schema && m_activeProfileId > 0) {
        if (const SchemaProfile *profile = m_schema->findProfile(m_activeProfileId)) {
            profileChannels = m_schema->channelsForProfile(m_activeProfileId);
            const int rowBytes = m_schema->rowByteSizeForProfile(m_activeProfileId);
            m_profileLabel->setText(QStringLiteral("%1 · %2 B").arg(profile->name).arg(rowBytes));
            m_profileLabel->setToolTip(QStringLiteral("Schema ID %1 | %2 bytes/row")
                                           .arg(m_activeProfileId)
                                           .arg(rowBytes));
        } else {
            m_profileLabel->setText(QStringLiteral("No profile"));
            m_profileLabel->setToolTip(QString());
        }
    } else {
        m_profileLabel->setText(QStringLiteral("No profile"));
        m_profileLabel->setToolTip(QString());
    }

    QSet<QString> validIds;
    for (const ChannelDef *ch : profileChannels) {
        if (ch->role == QStringLiteral("timestamp_ms"))
            continue;
        validIds.insert(ch->id);
    }

    // Remove plotted curves that aren't in the active profile
    for (auto it = m_graphs.begin(); it != m_graphs.end(); ) {
        if (!validIds.contains(it.key())) {
            m_plot->removeGraph(it.value());
            it = m_graphs.erase(it);
        } else {
            ++it;
        }
    }
    m_checkedIds.intersect(validIds);

    for (const ChannelDef *ch : profileChannels) {
        if (ch->role == QStringLiteral("timestamp_ms"))
            continue;

        auto *row = new QWidget(m_checksContainer);
        auto *rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(2, 0, 2, 0);
        rowLayout->setSpacing(6);

        auto *swatch = new QFrame(row);
        swatch->setFixedSize(8, 8);
        swatch->setStyleSheet(QStringLiteral(
                                  "background-color: %1; border-radius: 4px; border: none;"
                                  ).arg(ch->color.name()));

        const QString displayText = ch->unit.isEmpty()
                                        ? ch->name
                                        : QStringLiteral("%1 (%2)").arg(ch->name, ch->unit);

        auto *cb = new QCheckBox(displayText, row);
        cb->setStyleSheet(QStringLiteral("color: #d4d4d4; font-size: 11px;"));
        cb->setToolTip(QStringLiteral("%1 [id %2 | %3]").arg(ch->id).arg(ch->wireId).arg(ch->category));
        cb->setChecked(m_checkedIds.contains(ch->id));

        const QString id = ch->id;
        connect(cb, &QCheckBox::toggled, this, [this, id](bool checked) {
            setChannelChecked(id, checked);
        });

        rowLayout->addWidget(swatch);
        rowLayout->addWidget(cb, 1);

        m_checksLayout->insertWidget(m_checksLayout->count() - 1, row);

        ChannelEntry entry;
        entry.id = ch->id;
        entry.label = displayText;
        entry.color = ch->color;
        entry.row = row;
        entry.checkbox = cb;
        m_entries.append(entry);

        if (m_checkedIds.contains(ch->id) && !m_graphs.contains(ch->id)) {
            QCPGraph *g = m_plot->addGraph();
            g->setName(displayText);
            g->setPen(QPen(ch->color, 1.8));
            m_graphs.insert(ch->id, g);
        }
    }

    for (auto it = m_graphs.constBegin(); it != m_graphs.constEnd(); ++it)
        syncGraphData(it.key());

    updateLegendVisibility();
    updateActiveSummary();
    m_plot->replot();
}

void GraphPanelWidget::setSession(const TelemetrySession *session)
{
    m_session = session;
    refreshData();
}

void GraphPanelWidget::refreshData()
{
    for (auto it = m_graphs.constBegin(); it != m_graphs.constEnd(); ++it)
        syncGraphData(it.key());
    m_plot->replot(QCustomPlot::rpQueuedReplot);
}

void GraphPanelWidget::syncGraphData(const QString &id)
{
    QCPGraph *g = m_graphs.value(id, nullptr);
    if (!g)
        return;

    if (!m_session || m_session->rowCount() == 0) {
        g->data()->clear();
        return;
    }

    g->setData(m_session->timestamps(), m_session->values(id), true);
}

void GraphPanelWidget::setChannelChecked(const QString &id, bool checked)
{
    if (checked) {
        m_checkedIds.insert(id);
        if (!m_graphs.contains(id)) {
            for (const auto &entry : m_entries) {
                if (entry.id == id) {
                    QCPGraph *g = m_plot->addGraph();
                    g->setName(entry.label);
                    g->setPen(QPen(entry.color, 1.8));
                    m_graphs.insert(id, g);
                    syncGraphData(id);
                    break;
                }
            }
        }
    } else {
        m_checkedIds.remove(id);
        if (QCPGraph *g = m_graphs.take(id))
            m_plot->removeGraph(g);
    }

    updateLegendVisibility();
    updateActiveSummary();
    m_plot->replot();
}

void GraphPanelWidget::onClearClicked()
{
    m_checkedIds.clear();
    for (auto &entry : m_entries) {
        if (entry.checkbox) {
            entry.checkbox->blockSignals(true);
            entry.checkbox->setChecked(false);
            entry.checkbox->blockSignals(false);
        }
    }

    m_plot->clearGraphs();
    m_graphs.clear();
    updateLegendVisibility();
    updateActiveSummary();
    m_plot->replot();
}

void GraphPanelWidget::onFitClicked()
{
    if (m_graphs.isEmpty() || !m_session || m_session->rowCount() == 0)
        return;

    m_plot->rescaleAxes(true);
    m_plot->replot();
}

void GraphPanelWidget::updateActiveSummary()
{
    const int n = static_cast<int>(m_checkedIds.size());
    m_activeLabel->setText(QStringLiteral("%1 active").arg(n));

    QString tip;
    if (n > 0) {
        QStringList ids = m_checkedIds.values();
        ids.sort();
        tip = ids.join(QStringLiteral(", "));
    }
    m_activeLabel->setToolTip(tip);

    if (m_railCountLabel) {
        m_railCountLabel->setText(QString::number(n));
        m_railCountLabel->setVisible(n > 0);
        m_railCountLabel->setToolTip(tip);
    }
}

void GraphPanelWidget::updateLegendVisibility()
{
    m_plot->legend->setVisible(!m_graphs.isEmpty());
}
