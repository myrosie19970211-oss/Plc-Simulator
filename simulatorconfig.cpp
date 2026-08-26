#include "simulatorconfig.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>

namespace {

QJsonArray doubleArray(const double values[3])
{
    QJsonArray array;
    for (int i = 0; i < 3; ++i)
        array.append(values[i]);
    return array;
}

void readDoubleTriplet(const QJsonObject &object,
                       const char *key,
                       double target[3],
                       const double fallback[3])
{
    const QJsonValue value = object.value(QString::fromLatin1(key));
    if (!value.isArray())
        return;
    const QJsonArray array = value.toArray();
    for (int i = 0; i < 3 && i < array.size(); ++i)
        target[i] = array.at(i).toDouble(fallback[i]);
}

RoutePhysicsConfig routePhysicsFromJson(const QJsonObject &object,
                                        const RoutePhysicsConfig &fallback)
{
    RoutePhysicsConfig config = fallback;
    config.pressureMinMpa = object.value(QStringLiteral("pressureMinMpa")).toDouble(config.pressureMinMpa);
    config.pressureMaxMpa = object.value(QStringLiteral("pressureMaxMpa")).toDouble(config.pressureMaxMpa);
    config.fastChargeRateMpaPerSec =
        object.value(QStringLiteral("fastChargeRateMpaPerSec")).toDouble(config.fastChargeRateMpaPerSec);
    config.slowChargeRateMpaPerSec =
        object.value(QStringLiteral("slowChargeRateMpaPerSec")).toDouble(config.slowChargeRateMpaPerSec);
    config.exhaustRateMpaPerSec =
        object.value(QStringLiteral("exhaustRateMpaPerSec")).toDouble(config.exhaustRateMpaPerSec);
    config.idleLeakRateMpaPerSec =
        object.value(QStringLiteral("idleLeakRateMpaPerSec")).toDouble(config.idleLeakRateMpaPerSec);
    config.heightBaseMm = object.value(QStringLiteral("heightBaseMm")).toDouble(config.heightBaseMm);
    config.heightPerMpaMm = object.value(QStringLiteral("heightPerMpaMm")).toDouble(config.heightPerMpaMm);
    config.heightMinMm = object.value(QStringLiteral("heightMinMm")).toDouble(config.heightMinMm);
    config.heightMaxMm = object.value(QStringLiteral("heightMaxMm")).toDouble(config.heightMaxMm);
    return config;
}

QJsonObject routePhysicsToJson(const RoutePhysicsConfig &config)
{
    QJsonObject object;
    object.insert(QStringLiteral("pressureMinMpa"), config.pressureMinMpa);
    object.insert(QStringLiteral("pressureMaxMpa"), config.pressureMaxMpa);
    object.insert(QStringLiteral("fastChargeRateMpaPerSec"), config.fastChargeRateMpaPerSec);
    object.insert(QStringLiteral("slowChargeRateMpaPerSec"), config.slowChargeRateMpaPerSec);
    object.insert(QStringLiteral("exhaustRateMpaPerSec"), config.exhaustRateMpaPerSec);
    object.insert(QStringLiteral("idleLeakRateMpaPerSec"), config.idleLeakRateMpaPerSec);
    object.insert(QStringLiteral("heightBaseMm"), config.heightBaseMm);
    object.insert(QStringLiteral("heightPerMpaMm"), config.heightPerMpaMm);
    object.insert(QStringLiteral("heightMinMm"), config.heightMinMm);
    object.insert(QStringLiteral("heightMaxMm"), config.heightMaxMm);
    return object;
}

} // namespace

SimulatorConfig SimulatorConfig::loadDefault()
{
    return SimulatorConfig{};
}

SimulatorConfig SimulatorConfig::loadFromFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return loadDefault();

    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject())
        return loadDefault();
    return fromJson(document.object());
}

bool SimulatorConfig::saveToFile(const QString &path) const
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;

    const QJsonDocument document(toJson());
    file.write(document.toJson(QJsonDocument::Indented));
    return true;
}

QJsonObject SimulatorConfig::toJson() const
{
    QJsonObject root;
    root.insert(QStringLiteral("tickMs"), tickMs);
    root.insert(QStringLiteral("supplyPressureBaseMpa"), supplyPressureBaseMpa);

    QJsonArray routes;
    for (int i = 0; i < 3; ++i)
        routes.append(routePhysicsToJson(routePhysics[i]));
    root.insert(QStringLiteral("routePhysics"), routes);

    QJsonObject defaults;
    defaults.insert(QStringLiteral("setPressureMpa"), doubleArray(setPressureMpa));
    defaults.insert(QStringLiteral("exhaustPressureMpa"), doubleArray(exhaustPressureMpa));
    defaults.insert(QStringLiteral("arrivalPrecisionMpa"), doubleArray(arrivalPrecisionMpa));
    defaults.insert(QStringLiteral("arrivalRefreshPeriodSec"), arrivalRefreshPeriodSec);
    root.insert(QStringLiteral("defaults"), defaults);

    QJsonObject server;
    server.insert(QStringLiteral("port"), int(serverPort));
    server.insert(QStringLiteral("unitId"), int(unitId));
    server.insert(QStringLiteral("host"), serverHost);
    root.insert(QStringLiteral("server"), server);
    return root;
}

SimulatorConfig SimulatorConfig::fromJson(const QJsonObject &object)
{
    SimulatorConfig config = loadDefault();
    config.tickMs = object.value(QStringLiteral("tickMs")).toInt(config.tickMs);
    config.supplyPressureBaseMpa =
        object.value(QStringLiteral("supplyPressureBaseMpa")).toDouble(config.supplyPressureBaseMpa);

    const QJsonArray routes = object.value(QStringLiteral("routePhysics")).toArray();
    for (int i = 0; i < 3 && i < routes.size(); ++i) {
        if (routes.at(i).isObject())
            config.routePhysics[i] = routePhysicsFromJson(routes.at(i).toObject(), config.routePhysics[i]);
    }

    const QJsonObject defaults = object.value(QStringLiteral("defaults")).toObject();
    readDoubleTriplet(defaults, "setPressureMpa", config.setPressureMpa, config.setPressureMpa);
    readDoubleTriplet(defaults, "exhaustPressureMpa", config.exhaustPressureMpa, config.exhaustPressureMpa);
    readDoubleTriplet(defaults, "arrivalPrecisionMpa", config.arrivalPrecisionMpa, config.arrivalPrecisionMpa);
    config.arrivalRefreshPeriodSec =
        defaults.value(QStringLiteral("arrivalRefreshPeriodSec")).toInt(config.arrivalRefreshPeriodSec);

    const QJsonObject server = object.value(QStringLiteral("server")).toObject();
    config.serverPort = quint16(server.value(QStringLiteral("port")).toInt(config.serverPort));
    config.unitId = quint8(server.value(QStringLiteral("unitId")).toInt(config.unitId));
    config.serverHost = server.value(QStringLiteral("host")).toString(config.serverHost);
    return config;
}
