#pragma once

#include "modbustcpclient.h"
#include "modbustcpserver.h"
#include "plcdatamemory.h"
#include "plclogicengine.h"
#include "pointtable.h"
#include "pointwriteplanner.h"
#include "simulatorconfig.h"

#include <QLabel>
#include <QMainWindow>
#include <QMap>
#include <QTimer>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTableWidgetItem;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private:
    enum class WorkMode {
        Server,
        Client
    };

    enum Column {
        NameColumn = 0,
        ModbusColumn,
        ValueColumn,
        UnitColumn,
        StatusColumn,
        NoteColumn,
        ColumnCount
    };

    void buildUi();
    void populatePointTable();
    void connectSignals();
    void loadConfig();
    void saveConfig();
    void applyConfigToEngine();

    void refreshAll();
    void refreshFromMemory();
    void refreshFromClient();
    void updateRow(const QString &key, const QString &value, const QString &status = {});

    void startService();
    void stopService();
    void updateServiceState();
    void updateLogicSimulationState();

    void writePointValue(int row, const QString &text);
    void executeWriteAction(const PointWriteAction &action);
    void writeToMemory(const PointWriteAction &action);

    float decodeFloat32(quint16 first, quint16 second, const PointDefinition &point) const;
    PlcFloatFormat floatFormat() const;
    bool isManualEditEnabled() const;
    void log(const QString &message);
    void openPhysicsConfigDialog();

    PlcDataMemory m_memory;
    ModbusTcpServer m_server;
    ModbusTcpClient m_client;
    PlcLogicEngine m_logicEngine;
    SimulatorConfig m_config;
    QVector<PointDefinition> m_points;
    QMap<QString, int> m_rowsByKey;
    QTimer m_refreshTimer;
    WorkMode m_workMode = WorkMode::Server;
    bool m_serviceRunning = false;

    QComboBox *m_modeCombo = nullptr;
    QCheckBox *m_logicSimCheck = nullptr;
    QLineEdit *m_hostEdit = nullptr;
    QSpinBox *m_portSpin = nullptr;
    QSpinBox *m_unitSpin = nullptr;
    QSpinBox *m_refreshSpin = nullptr;
    QPushButton *m_serviceButton = nullptr;
    QPushButton *m_configButton = nullptr;
    QPushButton *m_refreshButton = nullptr;
    QTableWidget *m_table = nullptr;
    QPlainTextEdit *m_logEdit = nullptr;
    QLabel *m_statusLabel = nullptr;
};
