#include "pointwriteplanner.h"

#include "plcvaluecodec.h"

#include <QSet>

#include <cmath>
#include <limits>

namespace {

constexpr int kCommandPulseMs = 300;

bool isReadOnlyPoint(const PointDefinition &point)
{
    return point.block.contains(QStringLiteral("(RO)"), Qt::CaseInsensitive);
}

bool isCustomPoint(const PointDefinition &point)
{
    return point.key.startsWith(QStringLiteral("custom_"))
        || point.key.startsWith(QStringLiteral("dtm_"));
}

bool isBuiltInWritableKey(const QString &key)
{
    static const QSet<QString> keys = {
        QStringLiteral("valve_v2"),
        QStringLiteral("valve_v3"),
        QStringLiteral("valve_v4"),
        QStringLiteral("valve_v5"),
        QStringLiteral("valve_v6"),
        QStringLiteral("valve_v7"),
        QStringLiteral("valve_v8"),
        QStringLiteral("set_pressure_1"),
        QStringLiteral("set_pressure_2"),
        QStringLiteral("set_pressure_3"),
        QStringLiteral("exhaust_pressure_1"),
        QStringLiteral("exhaust_pressure_2"),
        QStringLiteral("exhaust_pressure_3"),
        QStringLiteral("arrival_precision_1"),
        QStringLiteral("arrival_precision_2"),
        QStringLiteral("arrival_precision_3"),
        QStringLiteral("arrival_refresh"),
        QStringLiteral("cmd_inflate"),
        QStringLiteral("cmd_deflate"),
        QStringLiteral("cmd_stop"),
        QStringLiteral("total_pressure"),
        QStringLiteral("zone_pressure_1"),
        QStringLiteral("zone_pressure_2"),
        QStringLiteral("zone_pressure_3"),
        QStringLiteral("height_1"),
        QStringLiteral("height_2"),
        QStringLiteral("height_3"),
        QStringLiteral("displacement"),
        QStringLiteral("temp_pressure_1"),
        QStringLiteral("temp_pressure_2"),
        QStringLiteral("temp_pressure_3"),
        QStringLiteral("arrival_status"),
        QStringLiteral("mark_inflate"),
        QStringLiteral("mark_slow"),
        QStringLiteral("mark_deflate"),
    };
    return keys.contains(key);
}

bool parseBoolValue(const QString &inputText, bool *value, QString *normalized)
{
    const QString text = inputText.trimmed().toLower();
    if (text == QStringLiteral("1")
        || text == QStringLiteral("on")
        || text == QStringLiteral("true")
        || text == QStringLiteral("yes")) {
        *value = true;
        if (normalized)
            *normalized = QStringLiteral("1");
        return true;
    }

    if (text == QStringLiteral("0")
        || text == QStringLiteral("off")
        || text == QStringLiteral("false")
        || text == QStringLiteral("no")) {
        *value = false;
        if (normalized)
            *normalized = QStringLiteral("0");
        return true;
    }

    return false;
}

bool parseNumber(const QString &inputText, double *value)
{
    const QString text = inputText.trimmed();
    if (text.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive)) {
        bool ok = false;
        const qulonglong parsed = text.mid(2).toULongLong(&ok, 16);
        if (!ok)
            return false;
        *value = double(parsed);
        return true;
    }

    if (text.startsWith(QStringLiteral("0b"), Qt::CaseInsensitive)) {
        bool ok = false;
        const qulonglong parsed = text.mid(2).toULongLong(&ok, 2);
        if (!ok)
            return false;
        *value = double(parsed);
        return true;
    }

    bool ok = false;
    const double parsed = text.toDouble(&ok);
    if (!ok)
        return false;

    *value = parsed;
    return true;
}

QString formatUInt16Display(quint16 rawValue, const PointDefinition &point)
{
    const double scaledValue = double(rawValue) * point.coefficient + point.valueOffset;
    if (point.presentationType == QStringLiteral("二进制数"))
        return QStringLiteral("0b%1").arg(rawValue, point.bitCount, 2, QLatin1Char('0'));
    if (point.presentationType == QStringLiteral("十六进制数"))
        return QStringLiteral("0x%1").arg(rawValue, 4, 16, QLatin1Char('0')).toUpper();
    return QString::number(scaledValue, 'f', point.decimals);
}

bool reverseScale(const PointDefinition &point,
                  double displayValue,
                  double *rawValue,
                  QString *errorMessage)
{
    if (std::abs(point.coefficient) < std::numeric_limits<double>::epsilon()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("Coefficient is zero; cannot convert display value back to raw register value.");
        return false;
    }

    const double raw = (displayValue - point.valueOffset) / point.coefficient;
    if (!std::isfinite(raw)) {
        if (errorMessage)
            *errorMessage = QStringLiteral("Computed raw register value is not finite.");
        return false;
    }

    *rawValue = raw;
    return true;
}

} // namespace

bool PointWritePlanner::isWritable(const PointDefinition &point)
{
    if (isReadOnlyPoint(point))
        return false;

    if (isCustomPoint(point))
        return true;

    return isBuiltInWritableKey(point.key) || point.simulated;
}

bool PointWritePlanner::buildWriteAction(const PointDefinition &point,
                                         const QString &inputText,
                                         PointWriteAction *action,
                                         QString *errorMessage)
{
    if (!action)
        return false;

    if (!isWritable(point)) {
        if (errorMessage)
            *errorMessage = QStringLiteral("This point is read-only in the demo.");
        return false;
    }

    if (inputText.trimmed().isEmpty()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("Value cannot be empty.");
        return false;
    }

    PointWriteAction nextAction;
    nextAction.address = point.protocolAddress;

    switch (point.kind) {
    case PointKind::Coil: {
        bool value = false;
        QString normalized;
        if (!parseBoolValue(inputText, &value, &normalized)) {
            if (errorMessage)
                *errorMessage = QStringLiteral("Coil values must be 0/1, ON/OFF, TRUE/FALSE, or YES/NO.");
            return false;
        }
        nextAction.type = PointWriteActionType::WriteSingleCoil;
        nextAction.boolValue = value;
        nextAction.normalizedDisplayValue = value ? QStringLiteral("ON") : QStringLiteral("OFF");
        break;
    }

    case PointKind::HoldingBit: {
        bool value = false;
        QString normalized;
        if (!parseBoolValue(inputText, &value, &normalized)) {
            if (errorMessage)
                *errorMessage = QStringLiteral("Bit values must be 0/1, ON/OFF, TRUE/FALSE, or YES/NO.");
            return false;
        }
        nextAction.bit = point.bitOffset;
        nextAction.boolValue = value;
        nextAction.normalizedDisplayValue = normalized;
        if (point.key.startsWith(QStringLiteral("cmd_")) && value) {
            nextAction.type = PointWriteActionType::PulseRegisterBit;
            nextAction.durationMs = kCommandPulseMs;
        } else {
            nextAction.type = PointWriteActionType::WriteRegisterBit;
        }
        break;
    }

    case PointKind::HoldingFloat32: {
        double displayValue = 0.0;
        if (!parseNumber(inputText, &displayValue)) {
            if (errorMessage)
                *errorMessage = QStringLiteral("Float points require a numeric value.");
            return false;
        }

        double rawValue = 0.0;
        if (!reverseScale(point, displayValue, &rawValue, errorMessage))
            return false;

        const float rawFloat = float(rawValue);
        if (!std::isfinite(rawFloat)) {
            if (errorMessage)
                *errorMessage = QStringLiteral("Float value is out of range.");
            return false;
        }

        const PlcFloatFormat format{
            PlcValueCodec::byteOrderFromText(point.byteOrder),
            PlcValueCodec::wordOrderFromText(point.wordOrder)
        };
        nextAction.type = PointWriteActionType::WriteMultipleRegisters;
        nextAction.registerValues = PlcValueCodec::encodeFloat32(rawFloat, format);
        nextAction.normalizedDisplayValue = QString::number(displayValue, 'f', point.decimals);
        break;
    }

    case PointKind::HoldingUInt16: {
        double displayValue = 0.0;
        if (!parseNumber(inputText, &displayValue)) {
            if (errorMessage)
                *errorMessage = QStringLiteral("Register values require a numeric value.");
            return false;
        }

        double rawValue = 0.0;
        if (!reverseScale(point, displayValue, &rawValue, errorMessage))
            return false;

        const long long rounded = std::llround(rawValue);
        if (rounded < 0 || rounded > 0xFFFF) {
            if (errorMessage)
                *errorMessage = QStringLiteral("Register value is out of the uint16 range (0..65535).");
            return false;
        }

        const quint16 rawRegister = quint16(rounded);
        nextAction.type = PointWriteActionType::WriteSingleRegister;
        nextAction.registerValues = {rawRegister};
        nextAction.normalizedDisplayValue = formatUInt16Display(rawRegister, point);
        break;
    }
    }

    *action = nextAction;
    return true;
}
