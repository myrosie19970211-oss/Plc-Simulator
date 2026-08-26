#include "modbustcpserver.h"

#include <QHostAddress>

namespace {

constexpr quint8 kExceptionIllegalFunction = 0x01;
constexpr quint8 kExceptionIllegalDataAddress = 0x02;
constexpr quint8 kExceptionIllegalDataValue = 0x03;

} // namespace

ModbusTcpServer::ModbusTcpServer(PlcDataMemory *memory, QObject *parent)
    : QObject(parent)
    , m_memory(memory)
{
    connect(&m_server, &QTcpServer::newConnection, this, &ModbusTcpServer::onNewConnection);
}

void ModbusTcpServer::setUnitId(quint8 unitId)
{
    m_unitId = unitId;
}

quint8 ModbusTcpServer::unitId() const
{
    return m_unitId;
}

bool ModbusTcpServer::listen(const QHostAddress &address, quint16 port)
{
    const bool ok = m_server.listen(address, port);
    emit listeningChanged(ok && m_server.isListening());
    if (ok)
        emit logMessage(QStringLiteral("Modbus TCP 服务器已启动 %1:%2").arg(address.toString()).arg(port));
    else
        emit logMessage(QStringLiteral("启动失败: %1").arg(m_server.errorString()));
    return ok;
}

void ModbusTcpServer::close()
{
    for (ClientContext &client : m_clients) {
        if (client.socket) {
            client.socket->disconnect(this);
            client.socket->disconnectFromHost();
            client.socket->deleteLater();
        }
    }
    m_clients.clear();
    emit clientCountChanged(0);
    m_server.close();
    emit listeningChanged(false);
    emit logMessage(QStringLiteral("Modbus TCP 服务器已停止"));
}

bool ModbusTcpServer::isListening() const
{
    return m_server.isListening();
}

int ModbusTcpServer::clientCount() const
{
    return m_clients.size();
}

void ModbusTcpServer::onNewConnection()
{
    while (QTcpSocket *socket = m_server.nextPendingConnection()) {
        ClientContext context;
        context.socket = socket;
        const int index = m_clients.size();
        m_clients.push_back(context);

        connect(socket, &QTcpSocket::readyRead, this, &ModbusTcpServer::onClientReadyRead);
        connect(socket, &QTcpSocket::disconnected, this, &ModbusTcpServer::onClientDisconnected);
        emit logMessage(QStringLiteral("客户端已连接: %1").arg(socket->peerAddress().toString()));
        emit clientCountChanged(m_clients.size());
        Q_UNUSED(index);
    }
}

void ModbusTcpServer::onClientReadyRead()
{
    auto *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket || !m_memory)
        return;

    ClientContext *context = nullptr;
    for (ClientContext &client : m_clients) {
        if (client.socket == socket) {
            context = &client;
            break;
        }
    }
    if (!context)
        return;

    context->buffer += socket->readAll();
    while (context->buffer.size() >= 7) {
        const quint16 length = readU16(context->buffer.constData() + 4);
        const int totalSize = 6 + length;
        if (length < 2 || totalSize > 260) {
            context->buffer.clear();
            emit logMessage(QStringLiteral("收到无效 ADU，连接已清空缓冲"));
            return;
        }
        if (context->buffer.size() < totalSize)
            return;

        const QByteArray request = context->buffer.left(totalSize);
        context->buffer.remove(0, totalSize);

        bool ok = false;
        const QByteArray response = processAdu(request, &ok);
        if (!response.isEmpty())
            socket->write(response);
        if (!ok)
            emit logMessage(QStringLiteral("Modbus 请求处理失败"));
    }
}

void ModbusTcpServer::onClientDisconnected()
{
    auto *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket)
        return;

    for (int i = 0; i < m_clients.size(); ++i) {
        if (m_clients.at(i).socket == socket) {
            emit logMessage(QStringLiteral("客户端已断开: %1").arg(socket->peerAddress().toString()));
            socket->deleteLater();
            m_clients.removeAt(i);
            emit clientCountChanged(m_clients.size());
            return;
        }
    }
}

QByteArray ModbusTcpServer::processAdu(const QByteArray &adu, bool *ok) const
{
    *ok = false;
    if (adu.size() < 8 || !m_memory)
        return {};

    const quint16 transactionId = readU16(adu.constData());
    const quint16 protocolId = readU16(adu.constData() + 2);
    const quint16 length = readU16(adu.constData() + 4);
    if (protocolId != 0 || length < 2 || adu.size() < 6 + length)
        return {};

    const quint8 unit = quint8(adu.at(6));
    const QByteArray pdu = adu.mid(7);
    if (pdu.isEmpty())
        return {};
    const quint8 function = quint8(pdu.at(0));

    auto buildException = [&](quint8 code) {
        QByteArray response;
        appendU16(response, transactionId);
        appendU16(response, 0);
        appendU16(response, 3);
        response.append(char(unit));
        response.append(char(function | 0x80));
        response.append(char(code));
        *ok = true;
        return response;
    };

    auto buildResponse = [&](const QByteArray &responsePdu) {
        QByteArray response;
        appendU16(response, transactionId);
        appendU16(response, 0);
        appendU16(response, quint16(1 + responsePdu.size()));
        response.append(char(unit));
        response.append(responsePdu);
        *ok = true;
        return response;
    };

    if (unit != m_unitId && unit != 0)
        return buildException(kExceptionIllegalDataValue);

    switch (function) {
    case 0x01: {
        if (pdu.size() < 5)
            return buildException(kExceptionIllegalDataValue);
        const quint16 start = readU16(pdu.constData() + 1);
        const quint16 count = readU16(pdu.constData() + 3);
        if (count == 0 || count > 2000)
            return buildException(kExceptionIllegalDataValue);
        const QVector<bool> values = m_memory->coils(start, count);
        QByteArray responsePdu;
        responsePdu.append(char(0x01));
        const int byteCount = (count + 7) / 8;
        responsePdu.append(char(byteCount));
        responsePdu.append(QByteArray(byteCount, char(0)));
        for (quint16 i = 0; i < count; ++i) {
            if (!values.at(i))
                continue;
            const int byteIndex = 2 + i / 8;
            responsePdu[byteIndex] = char(quint8(responsePdu.at(byteIndex)) | (1u << (i % 8)));
        }
        return buildResponse(responsePdu);
    }
    case 0x03: {
        if (pdu.size() < 5)
            return buildException(kExceptionIllegalDataValue);
        const quint16 start = readU16(pdu.constData() + 1);
        const quint16 count = readU16(pdu.constData() + 3);
        if (count == 0 || count > 125)
            return buildException(kExceptionIllegalDataValue);
        const QVector<quint16> values = m_memory->holdingRegisters(start, count);
        QByteArray responsePdu;
        responsePdu.append(char(0x03));
        responsePdu.append(char(count * 2));
        for (quint16 value : values)
            appendU16(responsePdu, value);
        return buildResponse(responsePdu);
    }
    case 0x05: {
        if (pdu.size() < 5)
            return buildException(kExceptionIllegalDataValue);
        const quint16 address = readU16(pdu.constData() + 1);
        const quint16 value = readU16(pdu.constData() + 3);
        if (value != 0x0000 && value != 0xFF00)
            return buildException(kExceptionIllegalDataValue);
        m_memory->setCoil(address, value == 0xFF00);
        return buildResponse(pdu);
    }
    case 0x06: {
        if (pdu.size() < 5)
            return buildException(kExceptionIllegalDataValue);
        const quint16 address = readU16(pdu.constData() + 1);
        const quint16 value = readU16(pdu.constData() + 3);
        m_memory->setHoldingRegister(address, value);
        return buildResponse(pdu);
    }
    case 0x10: {
        if (pdu.size() < 7)
            return buildException(kExceptionIllegalDataValue);
        const quint16 start = readU16(pdu.constData() + 1);
        const quint16 count = readU16(pdu.constData() + 3);
        const quint8 byteCount = quint8(pdu.at(5));
        if (count == 0 || count > 123 || byteCount != count * 2 || pdu.size() < 6 + byteCount)
            return buildException(kExceptionIllegalDataValue);
        QVector<quint16> values;
        values.reserve(count);
        for (int i = 0; i < count; ++i) {
            const int offset = 6 + i * 2;
            values.push_back(readU16(pdu.constData() + offset));
        }
        m_memory->setHoldingRegisters(start, values);
        QByteArray responsePdu;
        responsePdu.append(char(0x10));
        appendU16(responsePdu, start);
        appendU16(responsePdu, count);
        return buildResponse(responsePdu);
    }
    default:
        return buildException(kExceptionIllegalFunction);
    }
}

quint16 ModbusTcpServer::readU16(const char *data)
{
    return quint16((quint8(data[0]) << 8) | quint8(data[1]));
}

void ModbusTcpServer::appendU16(QByteArray &bytes, quint16 value)
{
    bytes.append(char((value >> 8) & 0xff));
    bytes.append(char(value & 0xff));
}
