#pragma once

#include <QString>
#include <QVector>

enum class PlcByteOrder {
    BigEndian,
    LittleEndian
};

enum class PlcWordOrder {
    BigEndian,
    LittleEndian
};

struct PlcFloatFormat {
    PlcByteOrder byteOrder = PlcByteOrder::BigEndian;
    PlcWordOrder wordOrder = PlcWordOrder::BigEndian;
};

class PlcValueCodec
{
public:
    static float decodeFloat32(quint16 first, quint16 second, const PlcFloatFormat &format);
    static QVector<quint16> encodeFloat32(float value, const PlcFloatFormat &format);

    static QString byteOrderText(PlcByteOrder order);
    static QString wordOrderText(PlcWordOrder order);
    static PlcByteOrder byteOrderFromText(const QString &text);
    static PlcWordOrder wordOrderFromText(const QString &text);
};
