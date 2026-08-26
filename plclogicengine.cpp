#include "plclogicengine.h"

#include <QtMath>

namespace {

constexpr quint16 kCommandRegister = 5;
constexpr quint16 kStopRegister = 90;
constexpr quint16 kMarkerRegister = 0;
constexpr int kInflateBit = 8;
constexpr int kDeflateBit = 10;
constexpr int kStopBit = 8;
constexpr int kMarkerInflateBit = 8;
constexpr int kMarkerSlowBit = 9;
constexpr int kMarkerDeflateBit = 10;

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

constexpr int kFastCoilIndexes[3] = {0, 2, 4};
constexpr int kExhaustCoilIndexes[3] = {1, 3, 5};
constexpr quint16 kCoilAddresses[7] = {1, 2, 3, 4, 5, 6, 7};

double clampValue(double value, double minValue, double maxValue)
{
    return qBound(minValue, value, maxValue);
}

} // namespace

PlcLogicEngine::PlcLogicEngine(PlcDataMemory *memory, QObject *parent)
    : QObject(parent)
    , m_memory(memory)
{
    m_timer.setSingleShot(false);
    connect(&m_timer, &QTimer::timeout, this, &PlcLogicEngine::tick);
}

void PlcLogicEngine::setConfig(const SimulatorConfig &config)
{
    m_config = config;
    if (m_memory) {
        m_memory->setHoldingRegister(kArrivalRefreshAddress, quint16(config.arrivalRefreshPeriodSec));
        for (int i = 0; i < 3; ++i) {
            m_memory->setFloat(kSetPressureAddresses[i], float(config.setPressureMpa[i]), m_floatFormat);
            m_memory->setFloat(kExhaustPressureAddresses[i], float(config.exhaustPressureMpa[i]), m_floatFormat);
            m_memory->setFloat(kArrivalPrecisionAddresses[i], float(config.arrivalPrecisionMpa[i]), m_floatFormat);
        }
    }
    m_timer.setInterval(qMax(20, config.tickMs));
}

SimulatorConfig PlcLogicEngine::config() const
{
    return m_config;
}

void PlcLogicEngine::start()
{
    m_prevInflateCmd = false;
    m_prevDeflateCmd = false;
    m_prevStopCmd = false;
    m_tempPressureElapsedSec = 0.0;
    m_tempPressureTimer.start();
    m_timer.start(m_timer.interval());
    emit statusMessage(QStringLiteral("PLC 逻辑模拟已启动"));
}

void PlcLogicEngine::stop()
{
    m_timer.stop();
    emit statusMessage(QStringLiteral("PLC 逻辑模拟已停止"));
}

bool PlcLogicEngine::isRunning() const
{
    return m_timer.isActive();
}

PlcLogicEngine::RunMode PlcLogicEngine::runMode() const
{
    return m_runMode;
}

bool PlcLogicEngine::risingEdge(bool previous, bool current)
{
    return !previous && current;
}

void PlcLogicEngine::setRunMode(RunMode mode)
{
    if (m_runMode == mode)
        return;
    m_runMode = mode;
    emit runModeChanged(mode);
    syncMarkerRegister();
}

void PlcLogicEngine::tick()
{
    if (!m_memory)
        return;

    const double dtSec = qMax(0.001, m_config.tickMs / 1000.0);
    processCommands();

    switch (m_runMode) {
    case RunMode::Inflating:
        applyInflatePhaseValves();
        break;
    case RunMode::Deflating:
        applyExhaustAutoClose();
        break;
    case RunMode::Idle:
        break;
    }

    updatePhysics(dtSec);
    refreshTempPressureIfNeeded(dtSec);
    updateArrivalStatus();
}

void PlcLogicEngine::processCommands()
{
    const bool inflateCmd = m_memory->registerBitAt(kCommandRegister, kInflateBit);
    const bool deflateCmd = m_memory->registerBitAt(kCommandRegister, kDeflateBit);
    const bool stopCmd = m_memory->registerBitAt(kStopRegister, kStopBit);

    if (risingEdge(m_prevStopCmd, stopCmd)) {
        closeAllValves();
        setRunMode(RunMode::Idle);
        emit statusMessage(QStringLiteral("收到停止命令，所有阀门已关闭"));
    } else if (risingEdge(m_prevInflateCmd, inflateCmd)) {
        applyInflateValves();
        setRunMode(RunMode::Inflating);
        for (int i = 0; i < 3; ++i)
            m_routes[i].fastValveTarget = true;
        emit statusMessage(QStringLiteral("收到充气命令，快充阀+慢充阀已打开"));
    } else if (risingEdge(m_prevDeflateCmd, deflateCmd)) {
        applyDeflateValves();
        setRunMode(RunMode::Deflating);
        for (int i = 0; i < 3; ++i)
            m_routes[i].exhaustValveTarget = true;
        emit statusMessage(QStringLiteral("收到放气命令，排气阀已打开"));
    }

    m_prevInflateCmd = inflateCmd;
    m_prevDeflateCmd = deflateCmd;
    m_prevStopCmd = stopCmd;
}

void PlcLogicEngine::applyInflateValves()
{
    m_memory->setAllValveCoils(true, false, true, false, true, false, true);
}

void PlcLogicEngine::applyDeflateValves()
{
    m_memory->setAllValveCoils(false, true, false, true, false, true, false);
}

void PlcLogicEngine::closeAllValves()
{
    m_memory->setAllValveCoils(false, false, false, false, false, false, false);
    for (int i = 0; i < 3; ++i) {
        m_routes[i].fastValveTarget = false;
        m_routes[i].exhaustValveTarget = false;
    }
}

void PlcLogicEngine::applyInflatePhaseValves()
{
    constexpr double kPressureEps = 1e-6;
    int belowCount = 0;
    int atOrAboveCount = 0;

    for (int i = 0; i < 3; ++i) {
        const double setPressure = m_memory->floatAt(kSetPressureAddresses[i], m_floatFormat);
        const double zonePressure = m_memory->floatAt(kZonePressureAddresses[i], m_floatFormat);
        if (zonePressure + kPressureEps < setPressure)
            ++belowCount;
        else
            ++atOrAboveCount;
    }

    if (belowCount == 3) {
        m_memory->setCoil(kCoilAddresses[6], false);
        for (int i = 0; i < 3; ++i) {
            m_memory->setCoil(kCoilAddresses[kFastCoilIndexes[i]], true);
            m_routes[i].fastValveTarget = true;
        }
        return;
    }

    if (atOrAboveCount == 3) {
        m_memory->setCoil(kCoilAddresses[6], true);
        for (int i = 0; i < 3; ++i) {
            m_memory->setCoil(kCoilAddresses[kFastCoilIndexes[i]], false);
            m_routes[i].fastValveTarget = false;
        }
        return;
    }

    m_memory->setCoil(kCoilAddresses[6], false);
    for (int i = 0; i < 3; ++i) {
        const double setPressure = m_memory->floatAt(kSetPressureAddresses[i], m_floatFormat);
        const double zonePressure = m_memory->floatAt(kZonePressureAddresses[i], m_floatFormat);
        const quint16 fastCoil = kCoilAddresses[kFastCoilIndexes[i]];
        if (zonePressure + kPressureEps >= setPressure) {
            m_memory->setCoil(fastCoil, false);
            m_routes[i].fastValveTarget = false;
        } else {
            m_memory->setCoil(fastCoil, true);
            m_routes[i].fastValveTarget = true;
        }
    }
}

void PlcLogicEngine::applyExhaustAutoClose()
{
    for (int i = 0; i < 3; ++i) {
        if (!m_routes[i].exhaustValveTarget)
            continue;

        const double exhaustThreshold = m_memory->floatAt(kExhaustPressureAddresses[i], m_floatFormat);
        const double zonePressure = m_memory->floatAt(kZonePressureAddresses[i], m_floatFormat);
        if (zonePressure <= exhaustThreshold + 1e-6) {
            const quint16 exhaustCoil = kCoilAddresses[kExhaustCoilIndexes[i]];
            m_memory->setCoil(exhaustCoil, false);
            m_routes[i].exhaustValveTarget = false;
            emit statusMessage(QStringLiteral("第 %1 路排气压力低于设定值，排气阀已关闭").arg(i + 1));
        }
    }

    bool anyExhaustOpen = false;
    for (int i = 0; i < 3; ++i) {
        if (m_routes[i].exhaustValveTarget) {
            anyExhaustOpen = true;
            break;
        }
    }
    if (!anyExhaustOpen && m_runMode == RunMode::Deflating)
        setRunMode(RunMode::Idle);
}

void PlcLogicEngine::updatePhysics(double dtSec)
{
    double maxZonePressure = 0.0;
    double avgHeight = 0.0;

    for (int i = 0; i < 3; ++i) {
        const RoutePhysicsConfig &physics = m_config.routePhysics[i];
        double zonePressure = m_memory->floatAt(kZonePressureAddresses[i], m_floatFormat);

        const bool fastOpen = m_memory->coilAt(kCoilAddresses[kFastCoilIndexes[i]]);
        const bool slowOpen = m_memory->coilAt(kCoilAddresses[6]);
        const bool exhaustOpen = m_memory->coilAt(kCoilAddresses[kExhaustCoilIndexes[i]]);

        if (exhaustOpen)
            zonePressure -= physics.exhaustRateMpaPerSec * dtSec;
        else if (fastOpen)
            zonePressure += physics.fastChargeRateMpaPerSec * dtSec;
        else if (slowOpen)
            zonePressure += physics.slowChargeRateMpaPerSec * dtSec;
        else
            zonePressure -= physics.idleLeakRateMpaPerSec * dtSec;

        zonePressure = clampValue(zonePressure, physics.pressureMinMpa, physics.pressureMaxMpa);
        m_memory->setFloat(kZonePressureAddresses[i], float(zonePressure), m_floatFormat);

        double height = physics.heightBaseMm + zonePressure * physics.heightPerMpaMm;
        height = clampValue(height, physics.heightMinMm, physics.heightMaxMm);
        m_memory->setFloat(kHeightAddresses[i], float(height), m_floatFormat);

        maxZonePressure = qMax(maxZonePressure, zonePressure);
        avgHeight += height;
    }

    m_memory->setFloat(kSupplyPressureAddress, float(m_config.supplyPressureBaseMpa), m_floatFormat);
    m_memory->setFloat(kDisplacementAddress, float(avgHeight / 3.0), m_floatFormat);
    Q_UNUSED(maxZonePressure);
}

void PlcLogicEngine::refreshTempPressureIfNeeded(double dtSec)
{
    m_tempPressureElapsedSec += dtSec;
    const int periodSec = qMax(1, int(m_memory->holdingRegisterAt(kArrivalRefreshAddress)));
    if (m_tempPressureElapsedSec + 1e-6 < periodSec)
        return;

    m_tempPressureElapsedSec = 0.0;
    for (int i = 0; i < 3; ++i) {
        const double zonePressure = m_memory->floatAt(kZonePressureAddresses[i], m_floatFormat);
        m_memory->setFloat(kTempPressureAddresses[i], float(zonePressure), m_floatFormat);
    }
}

void PlcLogicEngine::updateArrivalStatus()
{
    bool allSlowChargeReady = true;
    for (int i = 0; i < 3; ++i) {
        const bool slowOpen = m_memory->coilAt(kCoilAddresses[6]);
        const bool fastOpen = m_memory->coilAt(kCoilAddresses[kFastCoilIndexes[i]]);
        const bool exhaustOpen = m_memory->coilAt(kCoilAddresses[kExhaustCoilIndexes[i]]);
        const double setPressure = m_memory->floatAt(kSetPressureAddresses[i], m_floatFormat);
        const double zonePressure = m_memory->floatAt(kZonePressureAddresses[i], m_floatFormat);
        const double tempPressure = m_memory->floatAt(kTempPressureAddresses[i], m_floatFormat);
        const double delta = m_memory->floatAt(kArrivalPrecisionAddresses[i], m_floatFormat);

        const bool valvePattern = slowOpen && !fastOpen && !exhaustOpen;
        const bool pressureReady = zonePressure > setPressure;
        const bool stable = delta > 0.0 && qAbs(zonePressure - tempPressure) < delta;
        if (!(valvePattern && pressureReady && stable))
            allSlowChargeReady = false;
    }

    m_memory->setHoldingRegister(kArrivalStatusAddress, quint16(allSlowChargeReady ? 1 : 0));
}

void PlcLogicEngine::syncMarkerRegister()
{
    m_memory->setRegisterBit(kMarkerRegister, kMarkerInflateBit, m_runMode == RunMode::Inflating);
    m_memory->setRegisterBit(kMarkerRegister, kMarkerSlowBit,
                             m_runMode == RunMode::Inflating && m_memory->coilAt(kCoilAddresses[6]));
    m_memory->setRegisterBit(kMarkerRegister, kMarkerDeflateBit, m_runMode == RunMode::Deflating);
}
