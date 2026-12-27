#include "telemetrytablemodel.h"

#include "telemetryschema.h"
#include "telemetrysession.h"

#include <QColor>
#include <QFile>
#include <QTextStream>
#include <QtNumeric>

namespace {

int decimalsForChannel(const ChannelDef &ch)
{
    const QString t = ch.type.toLower();
    if (t == QStringLiteral("float32") || t == QStringLiteral("float") ||
        t == QStringLiteral("float64") || t == QStringLiteral("double")) {
        return 3;
    }
    if (t == QStringLiteral("bool"))
        return 0;

    const double absScale = qAbs(ch.scale);
    if (absScale <= 0.0 || qFuzzyCompare(absScale, 1.0) || absScale >= 1.0)
        return 0;
    if (absScale >= 0.1)
        return 1;
    if (absScale >= 0.01)
        return 2;
    if (absScale >= 0.001)
        return 3;
    return 4;
}

bool isFloatType(const QString &type)
{
    return type == QStringLiteral("float32") || type == QStringLiteral("float") ||
           type == QStringLiteral("float64") || type == QStringLiteral("double");
}

QString csvEscape(const QString &field)
{
    if (!field.contains(QLatin1Char(',')) &&
        !field.contains(QLatin1Char('"')) &&
        !field.contains(QLatin1Char('\n')) &&
        !field.contains(QLatin1Char('\r'))) {
        return field;
    }
    QString escaped = field;
    escaped.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QLatin1Char('"') + escaped + QLatin1Char('"');
}

} // namespace

TelemetryTableModel::TelemetryTableModel(QObject *parent)
    : QAbstractTableModel(parent)
{
}

void TelemetryTableModel::setSession(const TelemetrySession *session)
{
    beginResetModel();
    m_session = session;
    m_cachedRowCount = m_session ? m_session->rowCount() : 0;
    rebuildColumns();
    endResetModel();
}

void TelemetryTableModel::setActiveProfile(quint8 schemaId)
{
    if (m_activeProfileId == schemaId)
        return;

    beginResetModel();
    m_activeProfileId = schemaId;
    m_cachedRowCount = m_session ? m_session->rowCount() : 0;
    rebuildColumns();
    endResetModel();
}

void TelemetryTableModel::resetFromSchema()
{
    beginResetModel();
    m_cachedRowCount = m_session ? m_session->rowCount() : 0;
    rebuildColumns();
    endResetModel();
}

void TelemetryTableModel::syncRowCount()
{
    const int actual = m_session ? m_session->rowCount() : 0;
    if (actual == m_cachedRowCount)
        return;

    if (actual > m_cachedRowCount) {
        beginInsertRows(QModelIndex(), m_cachedRowCount, actual - 1);
        m_cachedRowCount = actual;
        endInsertRows();
    } else {
        beginResetModel();
        m_cachedRowCount = actual;
        endResetModel();
    }
}

void TelemetryTableModel::rebuildColumns()
{
    m_columns.clear();

    ColumnInfo timeCol;
    timeCol.id = QStringLiteral("time_s");
    timeCol.header = QStringLiteral("Time (s)");
    timeCol.unit = QStringLiteral("s");
    timeCol.type = QStringLiteral("float64");
    timeCol.decimals = 3;
    timeCol.isTimestamp = true;
    m_columns.append(timeCol);

    if (!m_session)
        return;

    const TelemetrySchema &schema = m_session->schema();
    QVector<const ChannelDef *> defs;

    if (m_activeProfileId > 0 && schema.findProfile(m_activeProfileId)) {
        defs = schema.channelsForProfile(m_activeProfileId);
    } else {
        const auto &all = schema.channels();
        defs.reserve(all.size());
        for (const ChannelDef &ch : all)
            defs.append(&ch);
    }

    for (const ChannelDef *ch : defs) {
        if (!ch || ch->role == QStringLiteral("timestamp_ms"))
            continue;

        ColumnInfo col;
        col.wireId = ch->wireId;
        col.id = ch->id;
        col.header = ch->unit.isEmpty()
                         ? ch->name
                         : QStringLiteral("%1 (%2)").arg(ch->name, ch->unit);
        col.unit = ch->unit;
        col.type = ch->type.toLower();
        col.scale = ch->scale;
        col.sessionCol = schema.indexOfId(ch->id);
        col.decimals = decimalsForChannel(*ch);
        col.isTimestamp = false;
        m_columns.append(col);
    }
}

int TelemetryTableModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_cachedRowCount;
}

int TelemetryTableModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(m_columns.size());
}

double TelemetryTableModel::valueAt(int row, int col, bool *ok) const
{
    if (ok)
        *ok = false;

    if (!m_session || row < 0 || row >= m_cachedRowCount || col < 0 || col >= m_columns.size())
        return qQNaN();

    const ColumnInfo &info = m_columns[col];
    if (info.isTimestamp) {
        const auto &ts = m_session->timestamps();
        if (row >= ts.size())
            return qQNaN();
        if (ok)
            *ok = true;
        return ts[row];
    }

    if (info.sessionCol < 0)
        return qQNaN();

    const auto &vals = m_session->valuesAt(info.sessionCol);
    if (row >= vals.size())
        return qQNaN();

    if (ok)
        *ok = true;
    return vals[row];
}

QString TelemetryTableModel::formatValue(const ColumnInfo &col, double val, bool forCsv) const
{
    if (qIsNaN(val))
        return forCsv ? QString() : QStringLiteral("—");

    if (col.isTimestamp)
        return QString::number(val, 'f', 3);

    if (forCsv && isFloatType(col.type))
        return QString::number(val, 'g', 8);

    if (col.decimals == 0)
        return QString::number(qRound64(val));

    return QString::number(val, 'f', col.decimals);
}

QVariant TelemetryTableModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || !m_session)
        return QVariant();

    const int row = index.row();
    const int col = index.column();
    if (row < 0 || row >= m_cachedRowCount || col < 0 || col >= m_columns.size())
        return QVariant();

    if (role == Qt::TextAlignmentRole)
        return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);

    if (role == Qt::DisplayRole) {
        bool ok = false;
        const double val = valueAt(row, col, &ok);
        return formatValue(m_columns[col], ok ? val : qQNaN(), false);
    }

    if (role == Qt::ForegroundRole) {
        bool ok = false;
        const double val = valueAt(row, col, &ok);
        if (!ok || qIsNaN(val))
            return QColor(0x52, 0x52, 0x52);
        if (m_columns[col].isTimestamp)
            return QColor(0x9a, 0x9a, 0x9a);
    }

    return QVariant();
}

QVariant TelemetryTableModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Vertical) {
        if (role == Qt::DisplayRole)
            return section + 1;
        if (role == Qt::TextAlignmentRole)
            return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);
        return QVariant();
    }

    if (section < 0 || section >= m_columns.size())
        return QVariant();

    const ColumnInfo &col = m_columns[section];
    if (role == Qt::DisplayRole)
        return col.header;

    if (role == Qt::ToolTipRole) {
        if (col.isTimestamp)
            return QStringLiteral("Sample timestamp (s)");
        return QStringLiteral("%1 [id %2 | %3 | scale %4]")
            .arg(col.id)
            .arg(col.wireId)
            .arg(col.type)
            .arg(col.scale);
    }

    return QVariant();
}

bool TelemetryTableModel::exportToCsv(const QString &filePath, QString *errorOut) const
{
    if (!m_session) {
        if (errorOut)
            *errorOut = QStringLiteral("No active telemetry session.");
        return false;
    }

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        if (errorOut)
            *errorOut = QStringLiteral("Could not write %1: %2").arg(filePath, file.errorString());
        return false;
    }

    QTextStream out(&file);

    for (int c = 0; c < m_columns.size(); ++c) {
        if (c > 0)
            out << ',';
        out << csvEscape(m_columns[c].header);
    }
    out << '\n';

    for (int r = 0; r < m_cachedRowCount; ++r) {
        for (int c = 0; c < m_columns.size(); ++c) {
            if (c > 0)
                out << ',';
            bool ok = false;
            const double val = valueAt(r, c, &ok);
            out << csvEscape(formatValue(m_columns[c], ok ? val : qQNaN(), true));
        }
        out << '\n';
    }

    file.close();
    return true;
}
