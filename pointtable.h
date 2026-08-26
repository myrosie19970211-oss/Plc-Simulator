#pragma once

#include <QSet>
#include <QString>
#include <QVector>

enum class PointKind {
    Coil,
    HoldingFloat32,
    HoldingBit,
    HoldingUInt16
};

struct PointDefinition {
    QString key;
    QString name;
    QString plcAddress;
    QString modbusAddress;
    PointKind kind;
    quint16 protocolAddress;
    int bit = -1;
    QString note;
    QString unit = QStringLiteral("--");
    QString block;
    quint16 quantity = 1;
    int bitOffset = 0;
    int bitCount = 1;
    double coefficient = 1.0;
    double valueOffset = 0.0;
    int decimals = 0;
    QString transferType;
    QString presentationType;
    QString byteOrder = QStringLiteral("大端");
    QString wordOrder = QStringLiteral("大端");
    bool manualEditable = true;
    bool simulated = false;
};

inline QString pointKindText(PointKind kind)
{
    switch (kind) {
    case PointKind::Coil:
        return QStringLiteral("线圈");
    case PointKind::HoldingFloat32:
        return QStringLiteral("32位浮点");
    case PointKind::HoldingBit:
        return QStringLiteral("寄存器位");
    case PointKind::HoldingUInt16:
        return QStringLiteral("16位整数");
    }
    return QStringLiteral("-");
}

inline QVector<PointDefinition> pointTable()
{
    QVector<PointDefinition> points = {
        {"valve_v3", QStringLiteral("快充阀 V3"), QStringLiteral("Q0.1"), QStringLiteral("100002"),
         PointKind::Coil, 1, -1, QStringLiteral("第1路快充")},
        {"valve_v2", QStringLiteral("放气阀 V2"), QStringLiteral("Q0.2"), QStringLiteral("100003"),
         PointKind::Coil, 2, -1, QStringLiteral("第1路放气")},
        {"valve_v4", QStringLiteral("快充阀 V4"), QStringLiteral("Q0.3"), QStringLiteral("100004"),
         PointKind::Coil, 3, -1, QStringLiteral("第2路快充")},
        {"valve_v7", QStringLiteral("放气阀 V7"), QStringLiteral("Q0.4"), QStringLiteral("100005"),
         PointKind::Coil, 4, -1, QStringLiteral("第2路放气")},
        {"valve_v5", QStringLiteral("快充阀 V5"), QStringLiteral("Q0.5"), QStringLiteral("100006"),
         PointKind::Coil, 5, -1, QStringLiteral("第3路快充")},
        {"valve_v8", QStringLiteral("放气阀 V8"), QStringLiteral("Q0.6"), QStringLiteral("100007"),
         PointKind::Coil, 6, -1, QStringLiteral("第3路放气")},
        {"valve_v6", QStringLiteral("慢充阀 V6"), QStringLiteral("Q0.7"), QStringLiteral("100008"),
         PointKind::Coil, 7, -1, QStringLiteral("共用慢充")},

        {"set_pressure_1", QStringLiteral("设定压力1 VD60"), QStringLiteral("VD60"), QStringLiteral("400031"),
         PointKind::HoldingFloat32, 30, -1, QStringLiteral("快充转慢充阈值1")},
        {"set_pressure_2", QStringLiteral("设定压力2 VD64"), QStringLiteral("VD64"), QStringLiteral("400033"),
         PointKind::HoldingFloat32, 32, -1, QStringLiteral("快充转慢充阈值2")},
        {"set_pressure_3", QStringLiteral("设定压力3 VD68"), QStringLiteral("VD68"), QStringLiteral("400035"),
         PointKind::HoldingFloat32, 34, -1, QStringLiteral("快充转慢充阈值3")},
        {"exhaust_pressure_1", QStringLiteral("排气到位压力1 VD72"), QStringLiteral("VD72"), QStringLiteral("400037"),
         PointKind::HoldingFloat32, 36, -1, QStringLiteral("排气到停止阈值1")},
        {"exhaust_pressure_2", QStringLiteral("排气到位压力2 VD76"), QStringLiteral("VD76"), QStringLiteral("400039"),
         PointKind::HoldingFloat32, 38, -1, QStringLiteral("排气到停止阈值2")},
        {"exhaust_pressure_3", QStringLiteral("排气到位压力3 VD80"), QStringLiteral("VD80"), QStringLiteral("400041"),
         PointKind::HoldingFloat32, 40, -1, QStringLiteral("排气到停止阈值3")},

        {"total_pressure", QStringLiteral("总压力 VD100"), QStringLiteral("VD100"), QStringLiteral("400051"),
         PointKind::HoldingFloat32, 50, -1, QStringLiteral("传感器压力")},
        {"zone_pressure_1", QStringLiteral("快1压力 VD110"), QStringLiteral("VD110"), QStringLiteral("400056"),
         PointKind::HoldingFloat32, 55, -1, QStringLiteral("第1路压力")},
        {"zone_pressure_2", QStringLiteral("快2压力 VD120"), QStringLiteral("VD120"), QStringLiteral("400061"),
         PointKind::HoldingFloat32, 60, -1, QStringLiteral("第2路压力")},
        {"zone_pressure_3", QStringLiteral("快3压力 VD130"), QStringLiteral("VD130"), QStringLiteral("400066"),
         PointKind::HoldingFloat32, 65, -1, QStringLiteral("第3路压力")},

        {"cmd_inflate", QStringLiteral("充气命令 V10.0"), QStringLiteral("V10.0"), QStringLiteral("400006.8"),
         PointKind::HoldingBit, 5, 8, QStringLiteral("上位机写脉冲")},
        {"cmd_deflate", QStringLiteral("放气命令 V10.2"), QStringLiteral("V10.2"), QStringLiteral("400006.10"),
         PointKind::HoldingBit, 5, 10, QStringLiteral("上位机写脉冲")},
        {"cmd_stop", QStringLiteral("停止命令 V180.0"), QStringLiteral("V180.0"), QStringLiteral("400091.8"),
         PointKind::HoldingBit, 90, 8, QStringLiteral("上位机写脉冲")},

        {"mark_inflate", QStringLiteral("快充标记 V0.0"), QStringLiteral("V0.0"), QStringLiteral("400001.8"),
         PointKind::HoldingBit, 0, 8, QStringLiteral("PLC 输出标记")},
        {"mark_slow", QStringLiteral("慢充标记 V0.1"), QStringLiteral("V0.1"), QStringLiteral("400001.9"),
         PointKind::HoldingBit, 0, 9, QStringLiteral("PLC 输出标记")},
        {"mark_deflate", QStringLiteral("放气标记 V0.2"), QStringLiteral("V0.2"), QStringLiteral("400001.10"),
         PointKind::HoldingBit, 0, 10, QStringLiteral("PLC 输出标记")},

        {"displacement", QStringLiteral("位移传感器 VD140"), QStringLiteral("VD140"), QStringLiteral("400071"),
         PointKind::HoldingFloat32, 70, -1, QStringLiteral("平均高度")},
        {"height_1", QStringLiteral("浮起高度1 VD150"), QStringLiteral("VD150"), QStringLiteral("400076"),
         PointKind::HoldingFloat32, 75, -1, QStringLiteral("第1路高度")},
        {"height_2", QStringLiteral("浮起高度2 VD160"), QStringLiteral("VD160"), QStringLiteral("400081"),
         PointKind::HoldingFloat32, 80, -1, QStringLiteral("第2路高度")},
        {"height_3", QStringLiteral("浮起高度3 VD170"), QStringLiteral("VD170"), QStringLiteral("400086"),
         PointKind::HoldingFloat32, 85, -1, QStringLiteral("第3路高度")},

        {"arrival_status", QStringLiteral("振动稳定 VW200"), QStringLiteral("VW200"), QStringLiteral("400101"),
         PointKind::HoldingUInt16, 100, -1, QStringLiteral("0未到位 1到位")},
        {"arrival_refresh", QStringLiteral("到位刷新周期 VW204"), QStringLiteral("VW204"), QStringLiteral("400103"),
         PointKind::HoldingUInt16, 102, -1, QStringLiteral("前溯时间(秒)")},

        {"temp_pressure_1", QStringLiteral("临时压力1 VD220"), QStringLiteral("VD220"), QStringLiteral("400111"),
         PointKind::HoldingFloat32, 110, -1, QStringLiteral("到位比较基准")},
        {"temp_pressure_2", QStringLiteral("临时压力2 VD224"), QStringLiteral("VD224"), QStringLiteral("400113"),
         PointKind::HoldingFloat32, 112, -1, QStringLiteral("到位比较基准")},
        {"temp_pressure_3", QStringLiteral("临时压力3 VD228"), QStringLiteral("VD228"), QStringLiteral("400115"),
         PointKind::HoldingFloat32, 114, -1, QStringLiteral("到位比较基准")},

        {"arrival_precision_1", QStringLiteral("到位精度1 VD250"), QStringLiteral("VD250"), QStringLiteral("400126"),
         PointKind::HoldingFloat32, 125, -1, QStringLiteral("稳定变化值δ")},
        {"arrival_precision_2", QStringLiteral("到位精度2 VD254"), QStringLiteral("VD254"), QStringLiteral("400128"),
         PointKind::HoldingFloat32, 127, -1, QStringLiteral("稳定变化值δ")},
        {"arrival_precision_3", QStringLiteral("到位精度3 VD258"), QStringLiteral("VD258"), QStringLiteral("400130"),
         PointKind::HoldingFloat32, 129, -1, QStringLiteral("稳定变化值δ")},
    };

    static const QSet<QString> simulatedKeys = {
        QStringLiteral("total_pressure"),
        QStringLiteral("zone_pressure_1"),
        QStringLiteral("zone_pressure_2"),
        QStringLiteral("zone_pressure_3"),
        QStringLiteral("mark_inflate"),
        QStringLiteral("mark_slow"),
        QStringLiteral("mark_deflate"),
        QStringLiteral("displacement"),
        QStringLiteral("height_1"),
        QStringLiteral("height_2"),
        QStringLiteral("height_3"),
        QStringLiteral("arrival_status"),
        QStringLiteral("temp_pressure_1"),
        QStringLiteral("temp_pressure_2"),
        QStringLiteral("temp_pressure_3"),
    };

    static const QSet<QString> valveKeys = {
        QStringLiteral("valve_v2"),
        QStringLiteral("valve_v3"),
        QStringLiteral("valve_v4"),
        QStringLiteral("valve_v5"),
        QStringLiteral("valve_v6"),
        QStringLiteral("valve_v7"),
        QStringLiteral("valve_v8"),
    };

    for (PointDefinition &point : points) {
        point.block = point.kind == PointKind::Coil
            ? QStringLiteral("线圈状态(RW)")
            : QStringLiteral("保持寄存器(RW)");
        point.quantity = point.kind == PointKind::HoldingFloat32 ? 2 : 1;
        point.bitOffset = point.kind == PointKind::HoldingBit ? point.bit : 0;
        point.bitCount = point.kind == PointKind::HoldingFloat32
            ? 32
            : (point.kind == PointKind::Coil || point.kind == PointKind::HoldingBit ? 1 : 16);
        point.decimals = point.kind == PointKind::HoldingFloat32 ? 3 : 0;
        point.simulated = simulatedKeys.contains(point.key) || valveKeys.contains(point.key);

        if (point.kind == PointKind::Coil || point.kind == PointKind::HoldingBit) {
            point.transferType = QStringLiteral("位数据");
            point.presentationType = QStringLiteral("二进制数");
        } else if (point.kind == PointKind::HoldingFloat32) {
            point.transferType = QStringLiteral("浮点数");
            point.presentationType = QStringLiteral("浮点数");
            if (point.key.contains(QStringLiteral("height")))
                point.unit = QStringLiteral("mm");
            else if (point.key.contains(QStringLiteral("pressure")))
                point.unit = QStringLiteral("MPa");
        } else {
            point.transferType = QStringLiteral("无符号整数");
            point.presentationType = QStringLiteral("十进制数");
        }

        if (point.key.startsWith(QStringLiteral("mark_"))
            || point.key.startsWith(QStringLiteral("temp_pressure_"))
            || point.key == QStringLiteral("arrival_status")
            || point.key == QStringLiteral("total_pressure")
            || point.key.startsWith(QStringLiteral("zone_pressure_"))
            || point.key.startsWith(QStringLiteral("height_"))
            || point.key == QStringLiteral("displacement"))
            point.manualEditable = false;
    }

    return points;
}
