#include "telemetrysession.h"

#include <QtNumeric>

void TelemetrySession::setSchema(const TelemetrySchema &schema)
{
    m_schema = schema;
    m_timestamps.clear();
    m_columns.clear();
    m_idToColumn.clear();

    const auto &channels = m_schema.channels();
    m_columns.resize(channels.size());
    for (int i = 0; i < channels.size(); ++i)
        m_idToColumn.insert(channels[i].id, i);
}

void TelemetrySession::clear()
{
    m_timestamps.clear();
    for (auto &col : m_columns)
        col.clear();
}

void TelemetrySession::appendSample(double timeSec, const QHash<QString, double> &valuesById)
{
    m_timestamps.append(timeSec);

    const auto &channels = m_schema.channels();
    for (int i = 0; i < channels.size(); ++i) {
        const auto &ch = channels[i];
        if (ch.role == QStringLiteral("timestamp_ms"))
            m_columns[i].append(timeSec);
        else
            m_columns[i].append(valuesById.value(ch.id, qQNaN()));
    }
}

const QVector<double> &TelemetrySession::values(const QString &id) const
{
    const auto it = m_idToColumn.constFind(id);
    if (it == m_idToColumn.constEnd())
        return m_empty;
    return m_columns[*it];
}

const QVector<double> &TelemetrySession::valuesAt(int column) const
{
    if (column < 0 || column >= m_columns.size())
        return m_empty;
    return m_columns[column];
}
