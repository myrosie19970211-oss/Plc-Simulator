#include "modbustcpclient.h"

#include <QDateTime>

ModbusTcpClient::ModbusTcpClient(QObject *parent)
    : QObject(parent)
{
    m_timeoutTimer.setInterval(3000);
    m_timeoutTimer.setSingleShot(true);
    connect(&m_timeoutTimer, &QTimer::timeout,
            this, &ModbusTcpClient::onRequestTimeout);
    connect(&m_socket, &QTcpSocket::readyRead,
            this, &ModbusTcpClient::onReadyRead);
    connect(&m_socket, &QTcpSocket::connected, this, [this] {
        emit logMessage(QStringLiteral("已连接到 Modbus TCP 服务器"));
        emit connectedChanged(true);
        startNextRequest();
    });
    connect(&m_socket, &QTcpSocket::disconnected, this, [this] {
        emit logMessage(QStringLiteral("已断开连接"));
        emit connectedChanged(false);
        failAllRequests(QStringLiteral("连接已断开"));
    });
    connect(&m_socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        const QString message = m_socket.errorString();
        emit errorMessage(message);
        emit logMessage(QStringLiteral("Socket 错误: %1").arg(message));
    });
}

void ModbusTcpClient::setUnitId(quint8 unitId)
{
    m_unitId = unitId;
}

quint8 ModbusTcpClient::unitId() const
{
    return m_unitId;
}

bool ModbusTcpClient::isConnected() const
{
    return m_socket.state() == QAbstractSocket::ConnectedState;
}

void ModbusTcpClient::connectToHost(const QString &host, quint16 port)
{
    if (m_socket.state() != QAbstractSocket::UnconnectedState)
        m_socket.abort();
    emit logMessage(QStringLiteral("正在连接 %1:%2 ...").arg(host).arg(port));
    m_socket.connectToHost(host, port);
}

void ModbusTcpClient::disconnectFromHost()
{
    failAllRequests(QStringLiteral("主动断开连接"));
    m_socket.disconnectFromHost();
}

void ModbusTcpClient::abortRequests()
{
    m_timeoutTimer.stop();
    m_queue.clear();
    m_active = Request{};
    m_hasActive = false;
    m_rxBuffer.clear();
    if (m_socket.state() != QAbstractSocket::UnconnectedState)
        m_socket.abort();
}

void ModbusTcpClient::readCoils(quint16 start, quint16 count,
                                CoilsCallback onDone,
                                ErrorCallback onError)
{
    QByteArray payload;
    appendU16(payload, start);
    appendU16(payload, count);

    Request request;
    request.functionCode = 0x01;
    request.payload = payload;
    request.onError = onError;
    request.onSuccess = [count, onDone](const QByteArray &pdu) {
        if (pdu.size() < 2)
            return;
        const int byteCount = quint8(pdu.at(1));
        QVector<bool> values;
        values.reserve(count);
        for (quint16 i = 0; i < count; ++i) {
            const int byteIndex = 2 + i / 8;
            const int bitIndex = i % 8;
            bool value = byteIndex < pdu.size() && (quint8(pdu.at(byteIndex)) & (1u << bitIndex));
            values.push_back(value);
        }
        if (byteCount == 0)
            values.clear();
        onDone(values);
    };
    enqueue(request);
}

void ModbusTcpClient::readDiscreteInputs(quint16 start, quint16 count,
                                         CoilsCallback onDone,
                                         ErrorCallback onError)
{
    QByteArray payload;
    appendU16(payload, start);
    appendU16(payload, count);

    Request request;
    request.functionCode = 0x02;
    request.payload = payload;
    request.onError = onError;
    request.onSuccess = [count, onDone](const QByteArray &pdu) {
        if (pdu.size() < 2)
            return;
        const int byteCount = quint8(pdu.at(1));
        QVector<bool> values;
        values.reserve(count);
        for (quint16 i = 0; i < count; ++i) {
            const int byteIndex = 2 + i / 8;
            const int bitIndex = i % 8;
            const bool value = byteIndex < pdu.size()
                && (quint8(pdu.at(byteIndex)) & (1u << bitIndex));
            values.push_back(value);
        }
        if (byteCount == 0)
            values.clear();
        onDone(values);
    };
    enqueue(request);
}

void ModbusTcpClient::readHoldingRegisters(quint16 start, quint16 count,
                                           RegistersCallback onDone,
                                           ErrorCallback onError)
{
    QByteArray payload;
    appendU16(payload, start);
    appendU16(payload, count);

    Request request;
    request.functionCode = 0x03;
    request.payload = payload;
    request.onError = onError;
    request.onSuccess = [count, onDone](const QByteArray &pdu) {
        QVector<quint16> values;
        if (pdu.size() < 2)
            return onDone(values);
        const int byteCount = quint8(pdu.at(1));
        for (int i = 0; i + 1 < byteCount && values.size() < count; i += 2) {
            const int offset = 2 + i;
            if (offset + 1 >= pdu.size())
                break;
            values.push_back(readU16(pdu.constData() + offset));
        }
        onDone(values);
    };
    enqueue(request);
}

void ModbusTcpClient::readInputRegisters(quint16 start, quint16 count,
                                         RegistersCallback onDone,
                                         ErrorCallback onError)
{
    QByteArray payload;
    appendU16(payload, start);
    appendU16(payload, count);

    Request request;
    request.functionCode = 0x04;
    request.payload = payload;
    request.onError = onError;
    request.onSuccess = [count, onDone](const QByteArray &pdu) {
        QVector<quint16> values;
        if (pdu.size() < 2)
            return onDone(values);
        const int byteCount = quint8(pdu.at(1));
        for (int i = 0; i + 1 < byteCount && values.size() < count; i += 2) {
            const int offset = 2 + i;
            if (offset + 1 >= pdu.size())
                break;
            values.push_back(readU16(pdu.constData() + offset));
        }
        onDone(values);
    };
    enqueue(request);
}

void ModbusTcpClient::writeSingleCoil(quint16 address, bool value,
                                      DoneCallback onDone,
                                      ErrorCallback onError)
{
    QByteArray payload;
    appendU16(payload, address);
    appendU16(payload, value ? 0xFF00 : 0x0000);

    Request request;
    request.functionCode = 0x05;
    request.payload = payload;
    request.onError = onError;
    request.onSuccess = [onDone](const QByteArray &) {
        if (onDone)
            onDone();
    };
    enqueue(request);
}

void ModbusTcpClient::writeSingleRegister(quint16 address, quint16 value,
                                          DoneCallback onDone,
                                          ErrorCallback onError)
{
    QByteArray payload;
    appendU16(payload, address);
    appendU16(payload, value);

    Request request;
    request.functionCode = 0x06;
    request.payload = payload;
    request.onError = onError;
    request.onSuccess = [onDone](const QByteArray &) {
        if (onDone)
            onDone();
    };
    enqueue(request);
}

void ModbusTcpClient::writeMultipleRegisters(quint16 start,
                                             const QVector<quint16> &values,
                                             DoneCallback onDone,
                                             ErrorCallback onError)
{
    if (values.isEmpty()) {
        if (onDone)
            onDone();
        return;
    }

    QByteArray payload;
    appendU16(payload, start);
    appendU16(payload, quint16(values.size()));
    payload.append(char(values.size() * 2));
    for (quint16 value : values)
        appendU16(payload, value);

    Request request;
    request.functionCode = 0x10;
    request.payload = payload;
    request.onError = onError;
    request.onSuccess = [onDone](const QByteArray &) {
        if (onDone)
            onDone();
    };
    enqueue(request);
}

void ModbusTcpClient::writeRegisterBit(quint16 address, int bit, bool value,
                                       DoneCallback onDone,
                                       ErrorCallback onError)
{
    if (bit < 0 || bit > 15) {
        const QString message = QStringLiteral("寄存器位偏移超出 0~15: bit%1").arg(bit);
        if (onError)
            onError(message);
        emit logMessage(message);
        return;
    }

    readHoldingRegisters(address, 1,
        [this, address, bit, value, onDone, onError](const QVector<quint16> &registers) {
            if (registers.isEmpty()) {
                if (onError)
                    onError(QStringLiteral("读寄存器失败: 地址 %1").arg(address));
                return;
            }
            quint16 next = registers.first();
            const quint16 mask = quint16(1u << bit);
            if (value)
                next = quint16(next | mask);
            else
                next = quint16(next & ~mask);
            writeSingleRegister(address, next, onDone, onError);
        },
        onError);
}

void ModbusTcpClient::pulseRegisterBit(quint16 address, int bit, int durationMs,
                                       DoneCallback onDone,
                                       ErrorCallback onError)
{
    writeRegisterBit(address, bit, true,
        [this, address, bit, durationMs, onDone, onError] {
            QTimer::singleShot(durationMs, this, [this, address, bit, onDone, onError] {
                writeRegisterBit(address, bit, false, onDone, onError);
            });
        },
        onError);
}

void ModbusTcpClient::onReadyRead()
{
    m_rxBuffer += m_socket.readAll();

    while (m_rxBuffer.size() >= 7) {
        const quint16 length = readU16(m_rxBuffer.constData() + 4);
        const int totalSize = 6 + length;
        if (length < 2) {
            m_rxBuffer.clear();
            failActiveRequest(QStringLiteral("无效 Modbus TCP 长度"));
            return;
        }
        if (m_rxBuffer.size() < totalSize)
            return;

        const QByteArray adu = m_rxBuffer.left(totalSize);
        m_rxBuffer.remove(0, totalSize);

        if (!m_hasActive) {
            emit logMessage(QStringLiteral("收到未匹配响应，已忽略"));
            continue;
        }

        const quint16 transactionId = readU16(adu.constData());
        const quint16 protocolId = readU16(adu.constData() + 2);
        const quint8 unit = quint8(adu.at(6));
        const QByteArray pdu = adu.mid(7);
        if (transactionId != m_active.transactionId || protocolId != 0 || unit != m_unitId) {
            failActiveRequest(QStringLiteral("响应头不匹配"));
            continue;
        }

        const quint8 function = quint8(pdu.at(0));
        if (function & 0x80) {
            const quint8 exceptionCode = pdu.size() > 1 ? quint8(pdu.at(1)) : 0;
            failActiveRequest(QStringLiteral("Modbus 异常: function=0x%1 code=0x%2")
                .arg(function, 2, 16, QLatin1Char('0'))
                .arg(exceptionCode, 2, 16, QLatin1Char('0')));
            continue;
        }

        if (function != m_active.functionCode) {
            failActiveRequest(QStringLiteral("功能码不匹配"));
            continue;
        }

        const auto callback = m_active.onSuccess;
        finishActiveRequest();
        if (callback)
            callback(pdu);
    }
}

void ModbusTcpClient::onRequestTimeout()
{
    failActiveRequest(QStringLiteral("请求超时"));
}

void ModbusTcpClient::enqueue(Request request)
{
    if (!isConnected()) {
        const QString message = QStringLiteral("未连接，无法发送请求");
        if (request.onError)
            request.onError(message);
        emit logMessage(message);
        return;
    }

    request.transactionId = m_nextTransactionId++;
    if (m_nextTransactionId == 0)
        m_nextTransactionId = 1;
    m_queue.enqueue(request);
    startNextRequest();
}

void ModbusTcpClient::startNextRequest()
{
    if (m_hasActive || m_queue.isEmpty() || !isConnected())
        return;

    m_active = m_queue.dequeue();
    m_hasActive = true;
    const QByteArray adu = buildAdu(m_active);
    m_socket.write(adu);
    m_socket.flush();
    m_timeoutTimer.start();
}

void ModbusTcpClient::finishActiveRequest()
{
    m_timeoutTimer.stop();
    m_hasActive = false;
    startNextRequest();
}

void ModbusTcpClient::failActiveRequest(const QString &message)
{
    m_timeoutTimer.stop();
    if (m_hasActive && m_active.onError)
        m_active.onError(message);
    emit errorMessage(message);
    emit logMessage(QStringLiteral("请求失败: %1").arg(message));
    m_hasActive = false;
    startNextRequest();
}

void ModbusTcpClient::failAllRequests(const QString &message)
{
    m_timeoutTimer.stop();
    if (m_hasActive && m_active.onError)
        m_active.onError(message);
    m_hasActive = false;
    while (!m_queue.isEmpty()) {
        const Request request = m_queue.dequeue();
        if (request.onError)
            request.onError(message);
    }
    m_rxBuffer.clear();
}

QByteArray ModbusTcpClient::buildAdu(const Request &request) const
{
    QByteArray adu;
    appendU16(adu, request.transactionId);
    appendU16(adu, 0);
    appendU16(adu, quint16(1 + 1 + request.payload.size()));
    adu.append(char(m_unitId));
    adu.append(char(request.functionCode));
    adu.append(request.payload);
    return adu;
}

quint16 ModbusTcpClient::readU16(const char *data)
{
    return quint16((quint8(data[0]) << 8) | quint8(data[1]));
}

void ModbusTcpClient::appendU16(QByteArray &bytes, quint16 value)
{
    bytes.append(char((value >> 8) & 0xff));
    bytes.append(char(value & 0xff));
}
