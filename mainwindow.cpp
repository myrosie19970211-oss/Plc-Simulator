#include "mainwindow.h"

#include "plcvaluecodec.h"
#include "pointwriteplanner.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QHostAddress>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QIcon>
#include <QVBoxLayout>

namespace {

QString configFilePath()
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/data/simulator_config.json");
}

QString runModeText(PlcLogicEngine::RunMode mode)
{
    switch (mode) {
    case PlcLogicEngine::RunMode::Inflating:
        return QStringLiteral("充气中");
    case PlcLogicEngine::RunMode::Deflating:
        return QStringLiteral("放气中");
    case PlcLogicEngine::RunMode::Idle:
        return QStringLiteral("空闲");
    }
    return QStringLiteral("-");
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_server(&m_memory, this)
    , m_logicEngine(&m_memory, this)
{
    setWindowTitle(QStringLiteral("上下位机模拟软件"));
    setWindowIcon(QIcon(QStringLiteral(":/app.png")));
    resize(1180, 760);

    loadConfig();
    m_memory.resetToDefaults(m_config);
    m_logicEngine.setConfig(m_config);
    m_client.setUnitId(m_config.unitId);
    m_server.setUnitId(m_config.unitId);

    m_points = pointTable();
    buildUi();
    populatePointTable();
    connectSignals();
    updateServiceState();
    updateLogicSimulationState();
    refreshFromMemory();
}

MainWindow::~MainWindow() = default;

void MainWindow::buildUi()
{
    auto *central = new QWidget(this);
    auto *rootLayout = new QVBoxLayout(central);

    auto *connGroup = new QGroupBox(QStringLiteral("连接与模式"), central);
    auto *connLayout = new QHBoxLayout(connGroup);

    m_modeCombo = new QComboBox(connGroup);
    m_modeCombo->addItem(QStringLiteral("TCP 服务器（默认）"), int(WorkMode::Server));
    m_modeCombo->addItem(QStringLiteral("TCP 客户端（调试）"), int(WorkMode::Client));

    m_logicSimCheck = new QCheckBox(QStringLiteral("逻辑模拟"), connGroup);
    m_logicSimCheck->setChecked(true);
    m_logicSimCheck->setToolTip(QStringLiteral("开启后模拟 PLC 阀控与压力/高度变化；关闭后可手动编辑寄存器"));

    m_hostEdit = new QLineEdit(m_config.serverHost, connGroup);
    m_hostEdit->setMinimumWidth(120);
    m_portSpin = new QSpinBox(connGroup);
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(m_config.serverPort);
    m_unitSpin = new QSpinBox(connGroup);
    m_unitSpin->setRange(0, 255);
    m_unitSpin->setValue(m_config.unitId);
    m_refreshSpin = new QSpinBox(connGroup);
    m_refreshSpin->setRange(100, 60000);
    m_refreshSpin->setSuffix(QStringLiteral(" ms"));
    m_refreshSpin->setValue(500);

    m_serviceButton = new QPushButton(QStringLiteral("启动服务器"), connGroup);
    m_configButton = new QPushButton(QStringLiteral("物理量配置…"), connGroup);
    m_refreshButton = new QPushButton(QStringLiteral("刷新"), connGroup);

    connLayout->addWidget(new QLabel(QStringLiteral("模式"), connGroup));
    connLayout->addWidget(m_modeCombo);
    connLayout->addWidget(m_logicSimCheck);
    connLayout->addSpacing(12);
    connLayout->addWidget(new QLabel(QStringLiteral("主机"), connGroup));
    connLayout->addWidget(m_hostEdit);
    connLayout->addWidget(new QLabel(QStringLiteral("端口"), connGroup));
    connLayout->addWidget(m_portSpin);
    connLayout->addWidget(new QLabel(QStringLiteral("Unit"), connGroup));
    connLayout->addWidget(m_unitSpin);
    connLayout->addWidget(new QLabel(QStringLiteral("刷新"), connGroup));
    connLayout->addWidget(m_refreshSpin);
    connLayout->addStretch();
    connLayout->addWidget(m_configButton);
    connLayout->addWidget(m_refreshButton);
    connLayout->addWidget(m_serviceButton);

    m_statusLabel = new QLabel(central);
    m_statusLabel->setStyleSheet(QStringLiteral("color:#2a7; font-weight:bold;"));

    m_table = new QTableWidget(0, ColumnCount, central);
    m_table->setHorizontalHeaderLabels({
        QStringLiteral("名称"),
        QStringLiteral("Modbus"),
        QStringLiteral("解析值"),
        QStringLiteral("单位"),
        QStringLiteral("状态"),
        QStringLiteral("备注"),
    });
    m_table->horizontalHeader()->setSectionResizeMode(NameColumn, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(NoteColumn, QHeaderView::Stretch);
    m_table->setAlternatingRowColors(true);

    m_logEdit = new QPlainTextEdit(central);
    m_logEdit->setReadOnly(true);
    m_logEdit->setMaximumBlockCount(500);
    m_logEdit->setMaximumHeight(160);

    rootLayout->addWidget(connGroup);
    rootLayout->addWidget(m_statusLabel);
    rootLayout->addWidget(m_table, 1);
    rootLayout->addWidget(m_logEdit);
    setCentralWidget(central);

    m_refreshTimer.setInterval(m_refreshSpin->value());
}

void MainWindow::populatePointTable()
{
    m_table->setRowCount(m_points.size());
    m_rowsByKey.clear();
    for (int row = 0; row < m_points.size(); ++row) {
        const PointDefinition &point = m_points.at(row);
        m_rowsByKey.insert(point.key, row);
        m_table->setItem(row, NameColumn, new QTableWidgetItem(point.name));
        m_table->setItem(row, ModbusColumn, new QTableWidgetItem(point.modbusAddress));
        m_table->setItem(row, UnitColumn, new QTableWidgetItem(point.unit));
        m_table->setItem(row, NoteColumn, new QTableWidgetItem(point.note));

        auto *valueItem = new QTableWidgetItem(QStringLiteral("-"));
        if (!isManualEditEnabled() && !point.manualEditable)
            valueItem->setFlags(valueItem->flags() & ~Qt::ItemIsEditable);
        m_table->setItem(row, ValueColumn, valueItem);
        m_table->setItem(row, StatusColumn, new QTableWidgetItem(QStringLiteral("就绪")));
    }
}

void MainWindow::connectSignals()
{
    connect(m_modeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] {
        m_workMode = WorkMode(m_modeCombo->currentData().toInt());
        stopService();
        updateLogicSimulationState();
        updateServiceState();
    });

    connect(m_logicSimCheck, &QCheckBox::toggled, this, [this](bool enabled) {
        if (m_workMode == WorkMode::Server && m_serviceRunning) {
            if (enabled)
                m_logicEngine.start();
            else
                m_logicEngine.stop();
        }
        updateLogicSimulationState();
        populatePointTable();
        refreshAll();
    });

    connect(m_serviceButton, &QPushButton::clicked, this, [this] {
        if (m_serviceRunning)
            stopService();
        else
            startService();
    });

    connect(m_refreshButton, &QPushButton::clicked, this, &MainWindow::refreshAll);
    connect(m_configButton, &QPushButton::clicked, this, &MainWindow::openPhysicsConfigDialog);
    connect(&m_refreshTimer, &QTimer::timeout, this, &MainWindow::refreshAll);
    connect(&m_memory, &PlcDataMemory::memoryChanged, this, [this] {
        if (m_workMode == WorkMode::Server)
            refreshFromMemory();
    });

    connect(&m_server, &ModbusTcpServer::logMessage, this, &MainWindow::log);
    connect(&m_client, &ModbusTcpClient::logMessage, this, &MainWindow::log);
    connect(&m_client, &ModbusTcpClient::errorMessage, this, &MainWindow::log);
    connect(&m_client, &ModbusTcpClient::connectedChanged, this, [this](bool connected) {
        m_serviceRunning = connected;
        updateServiceState();
        if (connected)
            m_refreshTimer.start();
        else
            m_refreshTimer.stop();
    });
    connect(&m_logicEngine, &PlcLogicEngine::statusMessage, this, &MainWindow::log);
    connect(&m_logicEngine, &PlcLogicEngine::runModeChanged, this, [this](PlcLogicEngine::RunMode mode) {
        if (m_workMode == WorkMode::Server && m_logicSimCheck->isChecked())
            m_statusLabel->setText(QStringLiteral("PLC 运行模式: %1 | 客户端: %2")
                                     .arg(runModeText(mode))
                                     .arg(m_server.clientCount()));
    });

    connect(m_table, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *item) {
        if (!item || item->column() != ValueColumn)
            return;
        writePointValue(item->row(), item->text());
    });
}

void MainWindow::loadConfig()
{
    m_config = SimulatorConfig::loadFromFile(configFilePath());
}

void MainWindow::saveConfig()
{
    m_config.serverPort = quint16(m_portSpin->value());
    m_config.unitId = quint8(m_unitSpin->value());
    m_config.serverHost = m_hostEdit->text().trimmed();
    m_config.saveToFile(configFilePath());
}

void MainWindow::applyConfigToEngine()
{
    m_logicEngine.setConfig(m_config);
    m_client.setUnitId(m_config.unitId);
    m_server.setUnitId(m_config.unitId);
}

PlcFloatFormat MainWindow::floatFormat() const
{
    return {PlcByteOrder::BigEndian, PlcWordOrder::BigEndian};
}

bool MainWindow::isManualEditEnabled() const
{
    return m_workMode == WorkMode::Server && !m_logicSimCheck->isChecked();
}

void MainWindow::startService()
{
    saveConfig();
    applyConfigToEngine();
    m_config.serverPort = quint16(m_portSpin->value());
    m_config.unitId = quint8(m_unitSpin->value());
    m_client.setUnitId(m_config.unitId);
    m_server.setUnitId(m_config.unitId);

    if (m_workMode == WorkMode::Server) {
        if (!m_server.listen(QHostAddress::Any, m_config.serverPort)) {
            log(QStringLiteral("服务器启动失败"));
            return;
        }
        m_serviceRunning = true;
        if (m_logicSimCheck->isChecked())
            m_logicEngine.start();
        m_refreshTimer.start(m_refreshSpin->value());
        log(QStringLiteral("服务器模式：上位机可连接 %1:%2")
                .arg(QStringLiteral("0.0.0.0"))
                .arg(m_config.serverPort));
    } else {
        m_client.connectToHost(m_hostEdit->text().trimmed(), quint16(m_portSpin->value()));
    }
    updateServiceState();
    refreshAll();
}

void MainWindow::stopService()
{
    m_refreshTimer.stop();
    m_logicEngine.stop();
    if (m_workMode == WorkMode::Server)
        m_server.close();
    else
        m_client.disconnectFromHost();
    m_serviceRunning = false;
    updateServiceState();
}

void MainWindow::updateServiceState()
{
    const bool serverMode = m_workMode == WorkMode::Server;
    m_hostEdit->setEnabled(!serverMode || !m_serviceRunning);
    m_logicSimCheck->setEnabled(serverMode);
    m_serviceButton->setText(m_serviceRunning
                                   ? (serverMode ? QStringLiteral("停止服务器") : QStringLiteral("断开连接"))
                                   : (serverMode ? QStringLiteral("启动服务器") : QStringLiteral("连接")));
    m_statusLabel->setText(serverMode
                               ? QStringLiteral("模式: 服务器 | 逻辑模拟: %1 | 客户端: %2")
                                     .arg(m_logicSimCheck->isChecked() ? QStringLiteral("开") : QStringLiteral("关"))
                                     .arg(m_server.clientCount())
                               : QStringLiteral("模式: 客户端调试工具"));
}

void MainWindow::updateLogicSimulationState()
{
    for (int row = 0; row < m_points.size(); ++row) {
        QTableWidgetItem *item = m_table->item(row, ValueColumn);
        if (!item)
            continue;
        const PointDefinition &point = m_points.at(row);
        const bool editable = isManualEditEnabled()
            || (m_workMode == WorkMode::Client && m_client.isConnected());
        if (editable)
            item->setFlags(item->flags() | Qt::ItemIsEditable);
        else
            item->setFlags(item->flags() & ~Qt::ItemIsEditable);
    }
}

void MainWindow::refreshAll()
{
    m_refreshTimer.setInterval(m_refreshSpin->value());
    if (m_workMode == WorkMode::Server)
        refreshFromMemory();
    else if (m_client.isConnected())
        refreshFromClient();
}

float MainWindow::decodeFloat32(quint16 first, quint16 second, const PointDefinition &point) const
{
    const PlcFloatFormat format{
        PlcValueCodec::byteOrderFromText(point.byteOrder),
        PlcValueCodec::wordOrderFromText(point.wordOrder)
    };
    return PlcValueCodec::decodeFloat32(first, second, format);
}

void MainWindow::refreshFromMemory()
{
    const QSignalBlocker blocker(m_table);
    for (const PointDefinition &point : m_points) {
        QString value;
        switch (point.kind) {
        case PointKind::Coil:
            value = m_memory.coilAt(point.protocolAddress) ? QStringLiteral("ON") : QStringLiteral("OFF");
            break;
        case PointKind::HoldingBit:
            value = m_memory.registerBitAt(point.protocolAddress, point.bitOffset)
                ? QStringLiteral("1")
                : QStringLiteral("0");
            break;
        case PointKind::HoldingFloat32: {
            const float decoded = m_memory.floatAt(point.protocolAddress, floatFormat());
            value = QString::number(decoded, 'f', point.decimals);
            break;
        }
        case PointKind::HoldingUInt16:
            value = QString::number(m_memory.holdingRegisterAt(point.protocolAddress));
            break;
        }
        updateRow(point.key, value, m_serviceRunning ? QStringLiteral("本地") : QStringLiteral("离线"));
    }
}

void MainWindow::refreshFromClient()
{
    for (const PointDefinition &point : m_points) {
        if (point.kind == PointKind::Coil) {
            m_client.readCoils(point.protocolAddress, 1,
                [this, point](const QVector<bool> &values) {
                    const QString value = !values.isEmpty() && values.first() ? QStringLiteral("ON") : QStringLiteral("OFF");
                    updateRow(point.key, value, QStringLiteral("已读"));
                },
                [this, point](const QString &error) {
                    updateRow(point.key, QStringLiteral("-"), error);
                });
        } else if (point.kind == PointKind::HoldingBit) {
            m_client.readHoldingRegisters(point.protocolAddress, 1,
                [this, point](const QVector<quint16> &values) {
                    const quint16 word = values.isEmpty() ? 0 : values.first();
                    const bool bit = (word >> point.bitOffset) & 1;
                    updateRow(point.key, bit ? QStringLiteral("1") : QStringLiteral("0"), QStringLiteral("已读"));
                },
                [this, point](const QString &error) {
                    updateRow(point.key, QStringLiteral("-"), error);
                });
        } else if (point.kind == PointKind::HoldingFloat32) {
            m_client.readHoldingRegisters(point.protocolAddress, 2,
                [this, point](const QVector<quint16> &values) {
                    if (values.size() < 2)
                        return;
                    const float decoded = decodeFloat32(values.at(0), values.at(1), point);
                    updateRow(point.key, QString::number(decoded, 'f', point.decimals), QStringLiteral("已读"));
                },
                [this, point](const QString &error) {
                    updateRow(point.key, QStringLiteral("-"), error);
                });
        } else {
            m_client.readHoldingRegisters(point.protocolAddress, 1,
                [this, point](const QVector<quint16> &values) {
                    const quint16 word = values.isEmpty() ? 0 : values.first();
                    updateRow(point.key, QString::number(word), QStringLiteral("已读"));
                },
                [this, point](const QString &error) {
                    updateRow(point.key, QStringLiteral("-"), error);
                });
        }
    }
}

void MainWindow::updateRow(const QString &key, const QString &value, const QString &status)
{
    const int row = m_rowsByKey.value(key, -1);
    if (row < 0)
        return;
    const QSignalBlocker blocker(m_table);
    if (QTableWidgetItem *valueItem = m_table->item(row, ValueColumn))
        valueItem->setText(value);
    if (QTableWidgetItem *statusItem = m_table->item(row, StatusColumn))
        statusItem->setText(status);
}

void MainWindow::writePointValue(int row, const QString &text)
{
    if (row < 0 || row >= m_points.size())
        return;
    if (m_workMode == WorkMode::Server && m_logicSimCheck->isChecked())
        return;

    const PointDefinition &point = m_points.at(row);
    PointWriteAction action;
    QString error;
    if (!PointWritePlanner::buildWriteAction(point, text, &action, &error)) {
        log(QStringLiteral("写入失败 [%1]: %2").arg(point.name, error));
        return;
    }

    if (m_workMode == WorkMode::Server)
        writeToMemory(action);
    else
        executeWriteAction(action);
}

void MainWindow::writeToMemory(const PointWriteAction &action)
{
    switch (action.type) {
    case PointWriteActionType::WriteSingleCoil:
        m_memory.setCoil(action.address, action.boolValue);
        break;
    case PointWriteActionType::WriteSingleRegister:
        if (!action.registerValues.isEmpty())
            m_memory.setHoldingRegister(action.address, action.registerValues.first());
        break;
    case PointWriteActionType::WriteMultipleRegisters:
        m_memory.setHoldingRegisters(action.address, action.registerValues);
        break;
    case PointWriteActionType::WriteRegisterBit:
        m_memory.setRegisterBit(action.address, action.bit, action.boolValue);
        break;
    case PointWriteActionType::PulseRegisterBit:
        m_memory.setRegisterBit(action.address, action.bit, true);
        QTimer::singleShot(action.durationMs > 0 ? action.durationMs : 300, this, [this, action] {
            m_memory.setRegisterBit(action.address, action.bit, false);
        });
        break;
    }
}

void MainWindow::executeWriteAction(const PointWriteAction &action)
{
    switch (action.type) {
    case PointWriteActionType::WriteSingleCoil:
        m_client.writeSingleCoil(action.address, action.boolValue);
        break;
    case PointWriteActionType::WriteSingleRegister:
        if (!action.registerValues.isEmpty())
            m_client.writeSingleRegister(action.address, action.registerValues.first());
        break;
    case PointWriteActionType::WriteMultipleRegisters:
        m_client.writeMultipleRegisters(action.address, action.registerValues);
        break;
    case PointWriteActionType::WriteRegisterBit:
        m_client.writeRegisterBit(action.address, action.bit, action.boolValue);
        break;
    case PointWriteActionType::PulseRegisterBit:
        m_client.pulseRegisterBit(action.address, action.bit, action.durationMs);
        break;
    }
}

void MainWindow::log(const QString &message)
{
    const QString line = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss "))
        + message;
    m_logEdit->appendPlainText(line);
}

void MainWindow::openPhysicsConfigDialog()
{
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("物理量与参数配置"));
    auto *layout = new QFormLayout(&dialog);

    auto *tickSpin = new QSpinBox(&dialog);
    tickSpin->setRange(20, 5000);
    tickSpin->setValue(m_config.tickMs);
    layout->addRow(QStringLiteral("逻辑刷新周期(ms)"), tickSpin);

    auto *supplySpin = new QDoubleSpinBox(&dialog);
    supplySpin->setDecimals(3);
    supplySpin->setRange(0.0, 2.0);
    supplySpin->setValue(m_config.supplyPressureBaseMpa);
    layout->addRow(QStringLiteral("总压力基准(MPa)"), supplySpin);

    auto *refreshSpin = new QSpinBox(&dialog);
    refreshSpin->setRange(1, 3600);
    refreshSpin->setValue(m_config.arrivalRefreshPeriodSec);
    layout->addRow(QStringLiteral("到位前溯时间 VW204(s)"), refreshSpin);

    QDoubleSpinBox *setPressureSpins[3];
    QDoubleSpinBox *exhaustSpins[3];
    QDoubleSpinBox *precisionSpins[3];
    QDoubleSpinBox *fastRateSpins[3];
    QDoubleSpinBox *slowRateSpins[3];
    QDoubleSpinBox *exhaustRateSpins[3];
    QDoubleSpinBox *heightRateSpins[3];

    for (int i = 0; i < 3; ++i) {
        setPressureSpins[i] = new QDoubleSpinBox(&dialog);
        setPressureSpins[i]->setDecimals(3);
        setPressureSpins[i]->setRange(0.0, 2.0);
        setPressureSpins[i]->setValue(m_config.setPressureMpa[i]);
        layout->addRow(QStringLiteral("设定压力%1(MPa)").arg(i + 1), setPressureSpins[i]);

        exhaustSpins[i] = new QDoubleSpinBox(&dialog);
        exhaustSpins[i]->setDecimals(3);
        exhaustSpins[i]->setRange(0.0, 2.0);
        exhaustSpins[i]->setValue(m_config.exhaustPressureMpa[i]);
        layout->addRow(QStringLiteral("排气到位压力%1(MPa)").arg(i + 1), exhaustSpins[i]);

        precisionSpins[i] = new QDoubleSpinBox(&dialog);
        precisionSpins[i]->setDecimals(4);
        precisionSpins[i]->setRange(0.0001, 1.0);
        precisionSpins[i]->setValue(m_config.arrivalPrecisionMpa[i]);
        layout->addRow(QStringLiteral("到位精度δ%1(MPa)").arg(i + 1), precisionSpins[i]);

        fastRateSpins[i] = new QDoubleSpinBox(&dialog);
        fastRateSpins[i]->setDecimals(4);
        fastRateSpins[i]->setRange(0.0001, 1.0);
        fastRateSpins[i]->setValue(m_config.routePhysics[i].fastChargeRateMpaPerSec);
        layout->addRow(QStringLiteral("快充速率%1(MPa/s)").arg(i + 1), fastRateSpins[i]);

        slowRateSpins[i] = new QDoubleSpinBox(&dialog);
        slowRateSpins[i]->setDecimals(4);
        slowRateSpins[i]->setRange(0.0001, 1.0);
        slowRateSpins[i]->setValue(m_config.routePhysics[i].slowChargeRateMpaPerSec);
        layout->addRow(QStringLiteral("慢充速率%1(MPa/s)").arg(i + 1), slowRateSpins[i]);

        exhaustRateSpins[i] = new QDoubleSpinBox(&dialog);
        exhaustRateSpins[i]->setDecimals(4);
        exhaustRateSpins[i]->setRange(0.0001, 1.0);
        exhaustRateSpins[i]->setValue(m_config.routePhysics[i].exhaustRateMpaPerSec);
        layout->addRow(QStringLiteral("排气速率%1(MPa/s)").arg(i + 1), exhaustRateSpins[i]);

        heightRateSpins[i] = new QDoubleSpinBox(&dialog);
        heightRateSpins[i]->setDecimals(1);
        heightRateSpins[i]->setRange(1.0, 1000.0);
        heightRateSpins[i]->setValue(m_config.routePhysics[i].heightPerMpaMm);
        layout->addRow(QStringLiteral("高度系数%1(mm/MPa)").arg(i + 1), heightRateSpins[i]);
    }

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    layout->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted)
        return;

    m_config.tickMs = tickSpin->value();
    m_config.supplyPressureBaseMpa = supplySpin->value();
    m_config.arrivalRefreshPeriodSec = refreshSpin->value();
    for (int i = 0; i < 3; ++i) {
        m_config.setPressureMpa[i] = setPressureSpins[i]->value();
        m_config.exhaustPressureMpa[i] = exhaustSpins[i]->value();
        m_config.arrivalPrecisionMpa[i] = precisionSpins[i]->value();
        m_config.routePhysics[i].fastChargeRateMpaPerSec = fastRateSpins[i]->value();
        m_config.routePhysics[i].slowChargeRateMpaPerSec = slowRateSpins[i]->value();
        m_config.routePhysics[i].exhaustRateMpaPerSec = exhaustRateSpins[i]->value();
        m_config.routePhysics[i].heightPerMpaMm = heightRateSpins[i]->value();
    }

    saveConfig();
    applyConfigToEngine();
    m_memory.resetToDefaults(m_config);
    refreshFromMemory();
    log(QStringLiteral("物理量配置已保存"));
}
