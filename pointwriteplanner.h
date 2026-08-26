#pragma once

#include "pointtable.h"

#include <QString>
#include <QVector>

enum class PointWriteActionType {
    WriteSingleCoil,
    WriteSingleRegister,
    WriteMultipleRegisters,
    WriteRegisterBit,
    PulseRegisterBit
};

struct PointWriteAction {
    PointWriteActionType type = PointWriteActionType::WriteSingleRegister;
    quint16 address = 0;
    QVector<quint16> registerValues;
    bool boolValue = false;
    int bit = 0;
    int durationMs = 0;
    QString normalizedDisplayValue;
};

class PointWritePlanner
{
public:
    static bool isWritable(const PointDefinition &point);
    static bool buildWriteAction(const PointDefinition &point,
                                 const QString &inputText,
                                 PointWriteAction *action,
                                 QString *errorMessage);
};
