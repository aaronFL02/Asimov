#ifndef TELEMETRYSCHEMA_H
#define TELEMETRYSCHEMA_H

#include <QByteArray>
#include <QColor>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QtGlobal>

struct ChannelDef {
    quint8 wireId = 0;                       // numeric ID sent in SCHEMA_INFO
    QString id;                              // string key used by graphs/table
    QString name;
    QString category;                        // kept for Config organization
    QString unit;
    QString role = QStringLiteral("custom");
    QString type = QStringLiteral("int16");
    double scale = 1.0;
    QColor color;

    int byteSize() const;
};

struct SchemaProfile {
    quint8 schemaId = 0;                     // 1..255 profile ID
    QString name;                            // e.g. "Default Run", "PID Tuning"
    QVector<quint8> wireIds;                 // ordered list of wire_id values
};

class TelemetrySchema
{
public:
    TelemetrySchema() = default;

    bool loadFromJsonFile(const QString &filePath, QString *errorOut = nullptr);
    bool loadFromJsonBytes(const QByteArray &jsonBytes, QString *errorOut = nullptr);

    bool loadProfilesFromJsonFile(const QString &filePath, QString *errorOut = nullptr);
    bool loadProfilesFromJsonBytes(const QByteArray &jsonBytes, QString *errorOut = nullptr);

    int version() const { return m_version; }
    int profilesVersion() const { return m_profilesVersion; }

    const QVector<ChannelDef> &channels() const { return m_channels; }
    const QStringList &categories() const { return m_categories; }
    const QVector<SchemaProfile> &profiles() const { return m_profiles; }

    int indexOfId(const QString &id) const;
    int indexOfWireId(quint8 wireId) const;
    const ChannelDef *findById(const QString &id) const;
    const ChannelDef *findByWireId(quint8 wireId) const;

    const SchemaProfile *findProfile(quint8 schemaId) const;
    QVector<const ChannelDef *> channelsForProfile(quint8 schemaId) const;
    int rowByteSizeForProfile(quint8 schemaId) const;

private:
    void rebuildIndices();
    void rebuildProfileIndex();

    int m_version = 1;
    int m_profilesVersion = 1;

    QVector<ChannelDef> m_channels;
    QStringList m_categories;
    QHash<QString, int> m_idToIndex;
    QHash<quint8, int> m_wireIdToIndex;

    QVector<SchemaProfile> m_profiles;
    QHash<quint8, int> m_profileIdToIndex;
};

#endif // TELEMETRYSCHEMA_H
