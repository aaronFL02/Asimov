#include "telemetryschema.h"

#include <QDebug>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

namespace {

QColor autoTraceColor(int idx)
{
    static const QColor kPalette[] = {
        QColor(0xf2, 0xf2, 0xf2), // crisp white
        QColor(0x38, 0xbd, 0xf8), // sky blue
        QColor(0xf5, 0x9e, 0x0b), // amber
        QColor(0x34, 0xd3, 0x99), // emerald
        QColor(0xf8, 0x71, 0x71), // coral red
        QColor(0xa7, 0x8b, 0xfa), // violet
        QColor(0x2d, 0xd4, 0xbf), // teal
        QColor(0xfb, 0x92, 0x3c), // orange
        QColor(0xa3, 0xe6, 0x35), // lime
        QColor(0x9c, 0xa3, 0xaf)  // slate grey
    };
    constexpr int count = sizeof(kPalette) / sizeof(kPalette[0]);
    return kPalette[idx % count];
}

} // namespace

int ChannelDef::byteSize() const
{
    const QString t = type.toLower();
    if (t == QStringLiteral("uint8") || t == QStringLiteral("int8") || t == QStringLiteral("bool"))
        return 1;
    if (t == QStringLiteral("uint16") || t == QStringLiteral("int16"))
        return 2;
    if (t == QStringLiteral("uint32") || t == QStringLiteral("int32") ||
        t == QStringLiteral("float32") || t == QStringLiteral("float"))
        return 4;
    if (t == QStringLiteral("float64") || t == QStringLiteral("double"))
        return 8;
    return 0;
}

bool TelemetrySchema::loadFromJsonFile(const QString &filePath, QString *errorOut)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut)
            *errorOut = QStringLiteral("Could not open %1: %2").arg(filePath, file.errorString());
        return false;
    }
    return loadFromJsonBytes(file.readAll(), errorOut);
}

bool TelemetrySchema::loadFromJsonBytes(const QByteArray &jsonBytes, QString *errorOut)
{
    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Invalid JSON: %1")
            .arg(parseError.error == QJsonParseError::NoError
                     ? QStringLiteral("root must be an object")
                     : parseError.errorString());
        }
        return false;
    }

    const QJsonObject root = doc.object();
    const QJsonArray vars = root.value(QStringLiteral("variables")).toArray();
    if (vars.isEmpty()) {
        if (errorOut)
            *errorOut = QStringLiteral("No entries found in 'variables' array.");
        return false;
    }

    QVector<ChannelDef> parsed;
    parsed.reserve(vars.size());
    QSet<quint8> seenWireIds;
    QSet<QString> seenKeys;

    int colorIdx = 0;
    for (const QJsonValue &val : vars) {
        if (!val.isObject())
            continue;

        const QJsonObject obj = val.toObject();
        const int rawWireId = obj.value(QStringLiteral("wire_id")).toInt(0);
        if (rawWireId <= 0 || rawWireId > 255) {
            if (errorOut)
                *errorOut = QStringLiteral("Invalid wire_id %1 (must be 1..255).").arg(rawWireId);
            return false;
        }

        ChannelDef ch;
        ch.wireId = static_cast<quint8>(rawWireId);
        ch.id = obj.value(QStringLiteral("key")).toString().trimmed();
        if (ch.id.isEmpty())
            continue;

        if (seenWireIds.contains(ch.wireId)) {
            if (errorOut)
                *errorOut = QStringLiteral("Duplicate wire_id %1.").arg(ch.wireId);
            return false;
        }
        if (seenKeys.contains(ch.id)) {
            if (errorOut)
                *errorOut = QStringLiteral("Duplicate key '%1'.").arg(ch.id);
            return false;
        }

        ch.name = obj.value(QStringLiteral("name")).toString().trimmed();
        if (ch.name.isEmpty())
            ch.name = ch.id;

        ch.category = obj.value(QStringLiteral("category")).toString().trimmed().toUpper();
        if (ch.category.isEmpty())
            ch.category = QStringLiteral("OTHER");

        ch.unit  = obj.value(QStringLiteral("unit")).toString().trimmed();
        ch.role  = obj.value(QStringLiteral("role")).toString(QStringLiteral("custom")).trimmed();
        ch.type  = obj.value(QStringLiteral("type")).toString(QStringLiteral("int16")).trimmed().toLower();
        ch.scale = obj.value(QStringLiteral("scale")).toDouble(1.0);

        const QString colorHex = obj.value(QStringLiteral("color")).toString().trimmed();
        const QColor parsedColor = QColor::fromString(colorHex);
        ch.color = parsedColor.isValid() ? parsedColor : autoTraceColor(colorIdx++);

        seenWireIds.insert(ch.wireId);
        seenKeys.insert(ch.id);
        parsed.append(ch);
    }

    m_version = root.value(QStringLiteral("version")).toInt(1);
    m_channels = parsed;
    rebuildIndices();
    return true;
}

bool TelemetrySchema::loadProfilesFromJsonFile(const QString &filePath, QString *errorOut)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut)
            *errorOut = QStringLiteral("Could not open %1: %2").arg(filePath, file.errorString());
        return false;
    }
    return loadProfilesFromJsonBytes(file.readAll(), errorOut);
}

bool TelemetrySchema::loadProfilesFromJsonBytes(const QByteArray &jsonBytes, QString *errorOut)
{
    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) {
            *errorOut = QStringLiteral("Invalid JSON: %1")
            .arg(parseError.error == QJsonParseError::NoError
                     ? QStringLiteral("root must be an object")
                     : parseError.errorString());
        }
        return false;
    }

    const QJsonObject root = doc.object();
    const QJsonArray arr = root.value(QStringLiteral("profiles")).toArray();
    if (arr.isEmpty()) {
        if (errorOut)
            *errorOut = QStringLiteral("No entries found in 'profiles' array.");
        return false;
    }

    QVector<SchemaProfile> parsed;
    parsed.reserve(arr.size());
    QSet<quint8> seenSchemaIds;

    for (const QJsonValue &val : arr) {
        if (!val.isObject())
            continue;

        const QJsonObject obj = val.toObject();
        const int rawId = obj.value(QStringLiteral("schema_id")).toInt(0);
        if (rawId <= 0 || rawId > 255) {
            if (errorOut)
                *errorOut = QStringLiteral("Invalid schema_id %1 (must be 1..255).").arg(rawId);
            return false;
        }

        const quint8 sid = static_cast<quint8>(rawId);
        if (seenSchemaIds.contains(sid)) {
            if (errorOut)
                *errorOut = QStringLiteral("Duplicate schema_id %1.").arg(sid);
            return false;
        }

        SchemaProfile profile;
        profile.schemaId = sid;
        profile.name = obj.value(QStringLiteral("name")).toString().trimmed();
        if (profile.name.isEmpty())
            profile.name = QStringLiteral("Schema %1").arg(sid);

        QSet<quint8> seenInProfile;
        const QJsonArray vars = obj.value(QStringLiteral("variables")).toArray();
        for (const QJsonValue &widVal : vars) {
            const int rawWid = widVal.toInt(0);
            if (rawWid <= 0 || rawWid > 255)
                continue;

            const quint8 wid = static_cast<quint8>(rawWid);
            if (seenInProfile.contains(wid))
                continue;

            if (!m_wireIdToIndex.isEmpty() && !m_wireIdToIndex.contains(wid))
                qWarning() << "Profile" << profile.name << "references unknown wire_id" << wid;

            seenInProfile.insert(wid);
            profile.wireIds.append(wid);
        }

        seenSchemaIds.insert(sid);
        parsed.append(profile);
    }

    m_profilesVersion = root.value(QStringLiteral("version")).toInt(1);
    m_profiles = parsed;
    rebuildProfileIndex();
    return true;
}

void TelemetrySchema::rebuildIndices()
{
    m_categories.clear();
    m_idToIndex.clear();
    m_wireIdToIndex.clear();

    for (int i = 0; i < m_channels.size(); ++i) {
        const ChannelDef &ch = m_channels[i];
        m_idToIndex.insert(ch.id, i);
        m_wireIdToIndex.insert(ch.wireId, i);

        if (ch.role == QStringLiteral("timestamp_ms"))
            continue;

        if (!m_categories.contains(ch.category))
            m_categories.append(ch.category);
    }
}

void TelemetrySchema::rebuildProfileIndex()
{
    m_profileIdToIndex.clear();
    for (int i = 0; i < m_profiles.size(); ++i)
        m_profileIdToIndex.insert(m_profiles[i].schemaId, i);
}

int TelemetrySchema::indexOfId(const QString &id) const
{
    return m_idToIndex.value(id, -1);
}

int TelemetrySchema::indexOfWireId(quint8 wireId) const
{
    return m_wireIdToIndex.value(wireId, -1);
}

const ChannelDef *TelemetrySchema::findById(const QString &id) const
{
    const int idx = indexOfId(id);
    return (idx >= 0) ? &m_channels[idx] : nullptr;
}

const ChannelDef *TelemetrySchema::findByWireId(quint8 wireId) const
{
    const int idx = indexOfWireId(wireId);
    return (idx >= 0) ? &m_channels[idx] : nullptr;
}

const SchemaProfile *TelemetrySchema::findProfile(quint8 schemaId) const
{
    const int idx = m_profileIdToIndex.value(schemaId, -1);
    return (idx >= 0) ? &m_profiles[idx] : nullptr;
}

QVector<const ChannelDef *> TelemetrySchema::channelsForProfile(quint8 schemaId) const
{
    QVector<const ChannelDef *> result;
    const SchemaProfile *profile = findProfile(schemaId);
    if (!profile)
        return result;

    result.reserve(profile->wireIds.size());
    for (quint8 wid : profile->wireIds) {
        if (const ChannelDef *ch = findByWireId(wid))
            result.append(ch);
    }
    return result;
}

int TelemetrySchema::rowByteSizeForProfile(quint8 schemaId) const
{
    int total = 0;
    const auto list = channelsForProfile(schemaId);
    for (const ChannelDef *ch : list)
        total += ch->byteSize();
    return total;
}
