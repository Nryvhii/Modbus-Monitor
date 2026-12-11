#ifndef DEVICETRANSPORT_H
#define DEVICETRANSPORT_H

#include <QObject>
#include <QModbusClient>
#include <QModbusReply>
#include <QTimer>
#include "ConfigStructs.h"
#include <QModbusTcpClient>
#include <QModbusRtuSerialMaster>
#include <QSerialPort>


class DeviceTransport : public QObject
{
    Q_OBJECT
public:
    explicit DeviceTransport(QObject *parent = nullptr);

    // 【新增】设备的身份牌
    void setDevId(int id) { m_deviceId = id; }
    int getDevId() const { return m_deviceId; }

    void startconnect(ConnectionConfig c);
    void setTaskParam(TaskConfig t);
    void readHoldingRegisters();
    void writeHoldingRegister(int targetSlave, int addr, int value);

signals:
    // 【修改】所有信号都带上 devId，让主界面知道数据是谁发来的
    void success_connected(int devId);
    void fail_disconnected(int devId);
    void sendreply(int devId, int startAddress, const QList<int> &values,double scale,double alarm_limit);
    void write_success(int devId, int addr, int val);
    void write_failed(int devId, int addr, QString reason);

private slots:
    void onStateChanged(QModbusDevice::State state);
    void onReadFinished(QModbusReply *reply);
    void onReconnectTimeout();

private:
    QModbusClient *m_modbusClient = nullptr;
    QTimer m_reconnectTimer;
    int m_sessionId = 0;
    int m_reconnectCount = 0;
    bool m_isbusy = false;

    int m_deviceId = -1;
    int slaveID = 1;
    int start_address = 0;
    int m_quantity = 10;
    int function_code = 3;
    double scale = 0.1;
    double alarm_limit = 0.1;
};

#endif // DEVICETRANSPORT_H
