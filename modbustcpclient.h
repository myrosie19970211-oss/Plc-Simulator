#pragma once

#include <QObject>
#include <QQueue>
#include <QTcpSocket>
#include <QTimer>
#include <functional>

class ModbusTcpClient : public QObject
{
    Q_OBJECT
public:
    using CoilsCallback = std::function<void(const QVector<bool> &)>;
    using RegistersCallback = std::function<void(const QVector<quint16> &)>;
    using DoneCallback = std::function<void()>;
    using ErrorCallback = std::function<void(const QString &)>;

    explicit ModbusTcpClient(QObject *parent = nullptr);

    void setUnitId(quint8 unitId);
    quint8 unitId() const;
    bool isConnected() const;

    void connectToHost(const QString &host, quint16 port);
    void disconnectFromHost();
    void abortRequests();

    void readCoils(quint16 start, quint16 count,
                   CoilsCallback onDone,
                   ErrorCallback onError = {});
    void readDiscreteInputs(quint16 start, quint16 count,
                            CoilsCallback onDone,
                            ErrorCallback onError = {});
    void readHoldingRegisters(quint16 start, quint16 count,
                              RegistersCallback onDone,
                              ErrorCallback onError = {});
    void readInputRegisters(quint16 start, quint16 count,
                            RegistersCallback onDone,
                            ErrorCallback onError = {});
    void writeSingleCoil(quint16 address, bool value,
                         DoneCallback onDone = {},
                         ErrorCallback onError = {});
    void writeSingleRegister(quint16 address, quint16 value,
                             DoneCallback onDone = {},
                             ErrorCallback onError = {});
    void writeMultipleRegisters(quint16 start, const QVector<quint16> &values,
                                DoneCallback onDone = {},
                                ErrorCallback onError = {});
    void writeRegisterBit(quint16 address, int bit, bool value,
                          DoneCallback onDone = {},
                          ErrorCallback onError = {});
    void pulseRegisterBit(quint16 address, int bit, int durationMs,
                          DoneCallback onDone = {},
                          ErrorCallback onError = {});

signals:
    void connectedChanged(bool connected);
    void logMessage(const QString &message);
    void errorMessage(const QString &message);

private slots:
    void onReadyRead();
    void onRequestTimeout();

private:
    struct Request {
        quint16 transactionId = 0;
        quint8 functionCode = 0;
        QByteArray payload;
        std::function<void(const QByteArray &)> onSuccess;
        ErrorCallback onError;
    };

    void enqueue(Request request);
    void startNextRequest();
    void finishActiveRequest();
    void failActiveRequest(const QString &message);
    void failAllRequests(const QString &message);
    QByteArray buildAdu(const Request &request) const;
    static quint16 readU16(const char *data);
    static void appendU16(QByteArray &bytes, quint16 value);

    QTcpSocket m_socket;
    QTimer m_timeoutTimer;
    QQueue<Request> m_queue;
    Request m_active;
    bool m_hasActive = false;
    quint16 m_nextTransactionId = 1;
    quint8 m_unitId = 1;
    QByteArray m_rxBuffer;
};
