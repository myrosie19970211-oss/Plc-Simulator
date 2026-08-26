#pragma once

#include "plcdatamemory.h"

#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>

class ModbusTcpServer : public QObject
{
    Q_OBJECT
public:
    explicit ModbusTcpServer(PlcDataMemory *memory, QObject *parent = nullptr);

    void setUnitId(quint8 unitId);
    quint8 unitId() const;

    bool listen(const QHostAddress &address, quint16 port);
    void close();
    bool isListening() const;
    int clientCount() const;

signals:
    void logMessage(const QString &message);
    void listeningChanged(bool listening);
    void clientCountChanged(int count);

private slots:
    void onNewConnection();
    void onClientReadyRead();
    void onClientDisconnected();

private:
    struct ClientContext {
        QTcpSocket *socket = nullptr;
        QByteArray buffer;
    };

    QByteArray processAdu(const QByteArray &adu, bool *ok) const;
    static quint16 readU16(const char *data);
    static void appendU16(QByteArray &bytes, quint16 value);

    QTcpServer m_server;
    PlcDataMemory *m_memory = nullptr;
    QVector<ClientContext> m_clients;
    quint8 m_unitId = 1;
};
