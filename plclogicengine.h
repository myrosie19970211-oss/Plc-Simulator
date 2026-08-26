#pragma once

#include "plcdatamemory.h"
#include "simulatorconfig.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

class PlcLogicEngine : public QObject
{
    Q_OBJECT
public:
    enum class RunMode {
        Idle,
        Inflating,
        Deflating
    };
    Q_ENUM(RunMode)

    explicit PlcLogicEngine(PlcDataMemory *memory, QObject *parent = nullptr);

    void setConfig(const SimulatorConfig &config);
    SimulatorConfig config() const;

    void start();
    void stop();
    bool isRunning() const;
    RunMode runMode() const;

signals:
    void runModeChanged(RunMode mode);
    void statusMessage(const QString &message);

private slots:
    void tick();

private:
    struct RouteState {
        bool fastValveTarget = false;
        bool exhaustValveTarget = false;
    };

    void processCommands();
    void applyInflateValves();
    void applyDeflateValves();
    void closeAllValves();
    void applyInflatePhaseValves();
    void applyExhaustAutoClose();
    void updatePhysics(double dtSec);
    void refreshTempPressureIfNeeded(double dtSec);
    void updateArrivalStatus();
    void syncMarkerRegister();
    void setRunMode(RunMode mode);

    static bool risingEdge(bool previous, bool current);

    PlcDataMemory *m_memory = nullptr;
    SimulatorConfig m_config;
    QTimer m_timer;
    QElapsedTimer m_tempPressureTimer;
    double m_tempPressureElapsedSec = 0.0;
    RunMode m_runMode = RunMode::Idle;
    RouteState m_routes[3];
    bool m_prevInflateCmd = false;
    bool m_prevDeflateCmd = false;
    bool m_prevStopCmd = false;
    const PlcFloatFormat m_floatFormat{
        PlcByteOrder::BigEndian,
        PlcWordOrder::BigEndian
    };
};
