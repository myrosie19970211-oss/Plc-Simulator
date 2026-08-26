#pragma once

#include <QJsonObject>
#include <QString>
#include <QVector>

struct RoutePhysicsConfig {
    double pressureMinMpa = 0.0;
    double pressureMaxMpa = 0.8;
    double fastChargeRateMpaPerSec = 0.05;
    double slowChargeRateMpaPerSec = 0.008;
    double exhaustRateMpaPerSec = 0.03;
    double idleLeakRateMpaPerSec = 0.002;
    double heightBaseMm = 0.0;
    double heightPerMpaMm = 120.0;
    double heightMinMm = 0.0;
    double heightMaxMm = 100.0;
};

struct SimulatorConfig {
    int tickMs = 100;
    double supplyPressureBaseMpa = 0.6;
    RoutePhysicsConfig routePhysics[3];
    double setPressureMpa[3] = {0.35, 0.36, 0.37};
    double exhaustPressureMpa[3] = {0.05, 0.05, 0.05};
    double arrivalPrecisionMpa[3] = {0.002, 0.002, 0.002};
    int arrivalRefreshPeriodSec = 5;
    quint16 serverPort = 502;
    quint8 unitId = 1;
    QString serverHost = QStringLiteral("127.0.0.1");

    static SimulatorConfig loadDefault();
    static SimulatorConfig loadFromFile(const QString &path);
    bool saveToFile(const QString &path) const;
    QJsonObject toJson() const;
    static SimulatorConfig fromJson(const QJsonObject &object);
};
