#include "plcdatamemory.h"

#include <QMutexLocker>
#include <QtMath>

namespace {

constexpr quint16 kSetPressureAddresses[3] = {30, 32, 34};
constexpr quint16 kExhaustPressureAddresses[3] = {36, 38, 40};
constexpr quint16 kZonePressureAddresses[3] = {55, 60, 65};
constexpr quint16 kHeightAddresses[3] = {75, 80, 85};
constexpr quint16 kTempPressureAddresses[3] = {110, 112, 114};
constexpr quint16 kArrivalPrecisionAddresses[3] = {125, 127, 129};

constexpr quint16 kSupplyPressureAddress = 50;
constexpr quint16 kDisplacementAddress = 70;
constexpr quint16 kArrivalStatusAddress = 100;
constexpr quint16 kArrivalRefreshAddress = 102;

const PlcFloatFormat kDefaultFloatFormat{
    PlcByteOrder::BigEndian,
    PlcWordOrder::BigEndian
};

} // namespace

PlcDataMemory::PlcDataMemory(QObject *parent)
    : QObject(parent)
    , m_coils(kCoilCount, false)
    , m_holdingRegisters(kHoldingRegisterCount, 0)
{
}

void PlcDataMemory::resetToDefaults(const SimulatorConfig &config)
{
    QMutexLocker locker(&m_mutex);
    m_coils.fill(false, kCoilCount);
    m_holdingRegisters.fill(0, kHoldingRegisterCount);

    locker.unlock();
    for (int i = 0; i < 3; ++i) {
        setFloat(kSetPressureAddresses[i], float(config.setPressureMpa[i]), kDefaultFloatFormat);
        setFloat(kExhaustPressureAddresses[i], float(config.exhaustPressureMpa[i]), kDefaultFloatFormat);
        setFloat(kZonePressureAddresses[i], 0.0f, kDefaultFloatFormat);
        setFloat(kHeightAddresses[i], float(config.routePhysics[i].heightBaseMm), kDefaultFloatFormat);
        setFloat(kTempPressureAddresses[i], 0.0f, kDefaultFloatFormat);
        setFloat(kArrivalPrecisionAddresses[i], float(config.arrivalPrecisionMpa[i]), kDefaultFloatFormat);
    }

    setFloat(kSupplyPressureAddress, float(config.supplyPressureBaseMpa), kDefaultFloatFormat);
    setFloat(kDisplacementAddress, 0.0f, kDefaultFloatFormat);
    setHoldingRegister(kArrivalStatusAddress, 0);
    setHoldingRegister(kArrivalRefreshAddress, quint16(config.arrivalRefreshPeriodSec));
    emit memoryChanged();
}

bool PlcDataMemory::coilAt(quint16 address) const
{
    QMutexLocker locker(&m_mutex);
    if (address >= quint16(m_coils.size()))
        return false;
    return m_coils.at(int(address));
}

void PlcDataMemory::setCoil(quint16 address, bool value)
{
    {
        QMutexLocker locker(&m_mutex);
        if (address >= quint16(m_coils.size()))
            return;
        m_coils[int(address)] = value;
    }
    emit memoryChanged();
}

QVector<bool> PlcDataMemory::coils(quint16 start, quint16 count) const
{
    QMutexLocker locker(&m_mutex);
    QVector<bool> values;
    values.reserve(count);
    for (quint16 i = 0; i < count; ++i) {
        const quint16 address = quint16(start + i);
        values.push_back(address < quint16(m_coils.size()) && m_coils.at(int(address)));
    }
    return values;
}

void PlcDataMemory::setCoils(quint16 start, const QVector<bool> &values)
{
    {
        QMutexLocker locker(&m_mutex);
        for (int i = 0; i < values.size(); ++i) {
            const quint16 address = quint16(start + i);
            if (address >= quint16(m_coils.size()))
                break;
            m_coils[int(address)] = values.at(i);
        }
    }
    emit memoryChanged();
}

quint16 PlcDataMemory::holdingRegisterAt(quint16 address) const
{
    QMutexLocker locker(&m_mutex);
    if (address >= quint16(m_holdingRegisters.size()))
        return 0;
    return m_holdingRegisters.at(int(address));
}

void PlcDataMemory::setHoldingRegister(quint16 address, quint16 value)
{
    {
        QMutexLocker locker(&m_mutex);
        if (address >= quint16(m_holdingRegisters.size()))
            return;
        m_holdingRegisters[int(address)] = value;
    }
    emit memoryChanged();
}

QVector<quint16> PlcDataMemory::holdingRegisters(quint16 start, quint16 count) const
{
    QMutexLocker locker(&m_mutex);
    QVector<quint16> values;
    values.reserve(count);
    for (quint16 i = 0; i < count; ++i) {
        const quint16 address = quint16(start + i);
        values.push_back(address < quint16(m_holdingRegisters.size())
                             ? m_holdingRegisters.at(int(address))
                             : 0);
    }
    return values;
}

void PlcDataMemory::setHoldingRegisters(quint16 start, const QVector<quint16> &values)
{
    {
        QMutexLocker locker(&m_mutex);
        for (int i = 0; i < values.size(); ++i) {
            const quint16 address = quint16(start + i);
            if (address >= quint16(m_holdingRegisters.size()))
                break;
            m_holdingRegisters[int(address)] = values.at(i);
        }
    }
    emit memoryChanged();
}

bool PlcDataMemory::registerBitAt(quint16 address, int bit) const
{
    if (bit < 0 || bit > 15)
        return false;
    const quint16 word = holdingRegisterAt(address);
    return (word >> bit) & 1;
}

void PlcDataMemory::setRegisterBit(quint16 address, int bit, bool value)
{
    if (bit < 0 || bit > 15)
        return;
    quint16 word = holdingRegisterAt(address);
    const quint16 mask = quint16(1u << bit);
    if (value)
        word = quint16(word | mask);
    else
        word = quint16(word & ~mask);
    setHoldingRegister(address, word);
}

float PlcDataMemory::floatAt(quint16 address, const PlcFloatFormat &format) const
{
    const quint16 first = holdingRegisterAt(address);
    const quint16 second = holdingRegisterAt(quint16(address + 1));
    return PlcValueCodec::decodeFloat32(first, second, format);
}

void PlcDataMemory::setFloat(quint16 address, float value, const PlcFloatFormat &format)
{
    const QVector<quint16> encoded = PlcValueCodec::encodeFloat32(value, format);
    if (encoded.size() < 2)
        return;
    setHoldingRegister(address, encoded.at(0));
    setHoldingRegister(quint16(address + 1), encoded.at(1));
}

void PlcDataMemory::setAllValveCoils(bool v3, bool v2, bool v5, bool v7, bool v4, bool v8, bool v6)
{
    setCoil(1, v3);
    setCoil(2, v2);
    setCoil(3, v5);
    setCoil(4, v7);
    setCoil(5, v4);
    setCoil(6, v8);
    setCoil(7, v6);
}
