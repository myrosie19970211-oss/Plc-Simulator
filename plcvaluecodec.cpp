#include "plcvaluecodec.h"

#include <QtGlobal>

#include <cstring>

namespace {

QByteArray registerBytes(quint16 value, PlcByteOrder byteOrder)
{
    const char high = char((value >> 8) & 0xff);
    const char low = char(value & 0xff);
    QByteArray bytes;
    if (byteOrder == PlcByteOrder::LittleEndian) {
        bytes.append(low);
        bytes.append(high);
    } else {
        bytes.append(high);
        bytes.append(low);
    }
    return bytes;
}

quint16 registerFromBytes(char first, char second, PlcByteOrder byteOrder)
{
    const uchar a = uchar(first);
    const uchar b = uchar(second);
    if (byteOrder == PlcByteOrder::LittleEndian)
        return quint16((quint16(b) << 8) | quint16(a));
    return quint16((quint16(a) << 8) | quint16(b));
}

} // namespace

float PlcValueCodec::decodeFloat32(quint16 first,
                                   quint16 second,
                                   const PlcFloatFormat &format)
{
    QByteArray bytes;
    if (format.wordOrder == PlcWordOrder::LittleEndian) {
        bytes.append(registerBytes(second, format.byteOrder));
        bytes.append(registerBytes(first, format.byteOrder));
    } else {
        bytes.append(registerBytes(first, format.byteOrder));
        bytes.append(registerBytes(second, format.byteOrder));
    }

    const quint32 bits = (quint32(uchar(bytes[0])) << 24)
        | (quint32(uchar(bytes[1])) << 16)
        | (quint32(uchar(bytes[2])) << 8)
        | quint32(uchar(bytes[3]));

    float value = 0.0f;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

QVector<quint16> PlcValueCodec::encodeFloat32(float value, const PlcFloatFormat &format)
{
    quint32 bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));

    QByteArray bytes;
    bytes.append(char((bits >> 24) & 0xff));
    bytes.append(char((bits >> 16) & 0xff));
    bytes.append(char((bits >> 8) & 0xff));
    bytes.append(char(bits & 0xff));

    quint16 first = registerFromBytes(bytes[0], bytes[1], format.byteOrder);
    quint16 second = registerFromBytes(bytes[2], bytes[3], format.byteOrder);
    if (format.wordOrder == PlcWordOrder::LittleEndian)
        qSwap(first, second);

    return {first, second};
}

QString PlcValueCodec::byteOrderText(PlcByteOrder order)
{
    return order == PlcByteOrder::LittleEndian
        ? QStringLiteral("小端")
        : QStringLiteral("大端");
}

QString PlcValueCodec::wordOrderText(PlcWordOrder order)
{
    return order == PlcWordOrder::LittleEndian
        ? QStringLiteral("小端")
        : QStringLiteral("大端");
}

PlcByteOrder PlcValueCodec::byteOrderFromText(const QString &text)
{
    return text == QStringLiteral("小端")
        ? PlcByteOrder::LittleEndian
        : PlcByteOrder::BigEndian;
}

PlcWordOrder PlcValueCodec::wordOrderFromText(const QString &text)
{
    return text == QStringLiteral("小端")
        ? PlcWordOrder::LittleEndian
        : PlcWordOrder::BigEndian;
}
