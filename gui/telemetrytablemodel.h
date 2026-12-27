#ifndef TELEMETRYTABLEMODEL_H
#define TELEMETRYTABLEMODEL_H

#include <QAbstractTableModel>
#include <QString>
#include <QVector>
#include <QtGlobal>

class TelemetrySession;

class TelemetryTableModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    explicit TelemetryTableModel(QObject *parent = nullptr);

    void setSession(const TelemetrySession *session);
    void setActiveProfile(quint8 schemaId);

    // Call after appending samples or clearing TelemetrySession
    void syncRowCount();

    // Call after reloading variables.json / schemas.json
    void resetFromSchema();

    bool exportToCsv(const QString &filePath, QString *errorOut = nullptr) const;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;

private:
    struct ColumnInfo {
        quint8 wireId = 0;
        QString id;
        QString header;
        QString unit;
        QString type;
        double scale = 1.0;
        int sessionCol = -1;
        int decimals = 3;
        bool isTimestamp = false;
    };

    void rebuildColumns();
    double valueAt(int row, int col, bool *ok = nullptr) const;
    QString formatValue(const ColumnInfo &col, double val, bool forCsv) const;

    const TelemetrySession *m_session = nullptr;
    quint8 m_activeProfileId = 0;
    int m_cachedRowCount = 0;
    QVector<ColumnInfo> m_columns;
};

#endif // TELEMETRYTABLEMODEL_H
