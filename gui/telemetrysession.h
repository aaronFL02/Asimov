#ifndef TELEMETRYSESSION_H
#define TELEMETRYSESSION_H

#include "telemetryschema.h"

#include <QHash>
#include <QString>
#include <QVector>

class TelemetrySession
{
public:
    TelemetrySession() = default;

    void setSchema(const TelemetrySchema &schema);
    void clear();

    void appendSample(double timeSec, const QHash<QString, double> &valuesById);

    int rowCount() const { return static_cast<int>(m_timestamps.size()); }
    const TelemetrySchema &schema() const { return m_schema; }
    const QVector<double> &timestamps() const { return m_timestamps; }
    const QVector<double> &values(const QString &id) const;
    const QVector<double> &valuesAt(int column) const;

private:
    TelemetrySchema m_schema;
    QVector<double> m_timestamps;
    QVector<QVector<double>> m_columns;
    QHash<QString, int> m_idToColumn;
    QVector<double> m_empty;
};

#endif // TELEMETRYSESSION_H
