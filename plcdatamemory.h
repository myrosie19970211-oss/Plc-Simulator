#pragma once

#include "plcvaluecodec.h"
#include "simulatorconfig.h"

#include <QMutex>
#include <QObject>
#include <QVector>

class PlcDataMemory : public QObject
{
    Q_OBJECT
public:
    static constexpr int kCoilCount = 16;
    static constexpr int kHoldingRegisterCount = 132;

    explicit PlcDataMemory(QObject *parent = nullptr);

    void resetToDefaults(const SimulatorConfig &config);

    bool coilAt(quint16 address) const;
    void setCoil(quint16 address, bool value);
    QVector<bool> coils(quint16 start, quint16 count) const;
    void setCoils(quint16 start, const QVector<bool> &values);

    quint16 holdingRegisterAt(quint16 address) const;
    void setHoldingRegister(quint16 address, quint16 value);
    QVector<quint16> holdingRegisters(quint16 start, quint16 count) const;
    void setHoldingRegisters(quint16 start, const QVector<quint16> &values);

    bool registerBitAt(quint16 address, int bit) const;
    void setRegisterBit(quint16 address, int bit, bool value);

    float floatAt(quint16 address, const PlcFloatFormat &format) const;
    void setFloat(quint16 address, float value, const PlcFloatFormat &format);

    void setAllValveCoils(bool v3, bool v2, bool v5, bool v7, bool v4, bool v8, bool v6);

signals:
    void memoryChanged();

private:
    mutable QMutex m_mutex;
    QVector<bool> m_coils;
    QVector<quint16> m_holdingRegisters;
};
