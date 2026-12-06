#ifndef DEVICETRANSPORT_H
#define DEVICETRANSPORT_H

#include <QModbusTcpClient>
#include <QObject>
#include <QModbusDataUnit>
#include <QModbusReply>
#include <QVariant>
#include <QDebug>
#include <QTimer>
#include <QtSerialBus/QModbusClient>
#include <QModbusRtuSerialMaster>
#include <QSerialPort>
#include <QModbusTcpClient>
#include "ConfigStructs.h"


class DeviceTransport : public QObject
{
    Q_OBJECT
public:
    explicit DeviceTransport(QObject *parent = nullptr);

    void onStateChanged(QModbusDevice::State state);
    // 读取寄存器的函数
    void readHoldingRegisters();
    // 读取请求完成的回调
    void onReadFinished(QModbusReply* reply);

    void startconnect(ConnectionConfig c);

    void setTaskParam(TaskConfig t);

    void onReconnectTimeout();

signals:
    void success_connected();
    void fail_disconnected();
    void sendreply(int startAddress, const QList<int> &values);


private:
    QModbusClient *m_modbusClient = nullptr;
    bool m_isbusy = false;
    int slaveID = 0;
    int start_address;
    int m_quantity;
    QTimer m_reconnectTimer;
    int m_reconnectCount = 0; // 重连次数
    int m_sessionId = 0; // 会话序号，用来作废迟到的 reply

private slots:

};

#endif // DEVICETRANSPORT_H
