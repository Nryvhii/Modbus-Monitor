#include "devicetransport.h"
#include <QDebug>

DeviceTransport::DeviceTransport(QObject *parent) : QObject(parent)
{
    m_reconnectTimer.setInterval(2000);
    connect(&m_reconnectTimer, &QTimer::timeout, this, &DeviceTransport::onReconnectTimeout);
}

void DeviceTransport::onStateChanged(QModbusDevice::State state)
{
    if(state == QModbusDevice::ConnectedState){
        m_reconnectTimer.stop();
        m_reconnectCount = 0;
        emit success_connected(m_deviceId); // 【修改】
    }
    else if (state == QModbusDevice::UnconnectedState) {
        m_isbusy = false;
        emit fail_disconnected(m_deviceId); // 【修改】
        if (!m_reconnectTimer.isActive()) {
            m_reconnectTimer.start(2000); // 2秒后发起重连
        }
    }
}

void DeviceTransport::readHoldingRegisters()
{
    if (!m_modbusClient || m_modbusClient->state() != QModbusDevice::ConnectedState) return;
    if(m_isbusy) return;

    QModbusDataUnit::RegisterType regType;
    if(function_code == 3) regType = QModbusDataUnit::HoldingRegisters;
    else if(function_code == 4) regType = QModbusDataUnit::InputRegisters;
    else return;

    QModbusDataUnit readUnit(regType, start_address, m_quantity);
    QModbusReply *reply = m_modbusClient->sendReadRequest(readUnit, slaveID);
    if (!reply) return;

    m_isbusy = true;
    connect(reply, &QModbusReply::finished, this, [=](){ onReadFinished(reply); });

    // 看门狗
    QTimer::singleShot(2000, this, [this](){
        if (m_isbusy) m_isbusy = false;
    });
}

void DeviceTransport::onReadFinished(QModbusReply *reply)
{
    if(!reply) { m_isbusy = false; return; }
    if(reply->error() == QModbusDevice::ProtocolError) {
        qWarning() << "寄存器不存在";
    }
    else if(reply->error() != QModbusDevice::NoError){
        reply->deleteLater(); m_isbusy = false; return;
    }

    const QModbusDataUnit unit = reply->result();
    m_reconnectCount = 0;
    int start_addr = unit.startAddress();
    QList<int> values;
    for(int i = 0; i < unit.valueCount(); i++){
        values.append(static_cast<int>(unit.value(i)));
    }

    emit sendreply(m_deviceId, start_addr, values,scale,alarm_limit); // 【修改】
    reply->deleteLater();
    m_isbusy = false;
}

void DeviceTransport::startconnect(ConnectionConfig c)
{
    m_isbusy = false;
    if (m_modbusClient) {
        QModbusClient *old = m_modbusClient;
        m_modbusClient = nullptr;
        disconnect(old, nullptr, this, nullptr);
        old->disconnectDevice();
        old->deleteLater();
    }
    m_sessionId++;
    m_reconnectCount = 0;

    if(c.typeStr == "tcp"){
        m_modbusClient = new QModbusTcpClient(this);
        m_modbusClient->setConnectionParameter(QModbusDevice::NetworkAddressParameter,c.ip);
        m_modbusClient->setConnectionParameter(QModbusDevice::NetworkPortParameter,c.port);
    }
    else if(c.typeStr == "rtu"){
        m_modbusClient = new QModbusRtuSerialMaster(this);
        m_modbusClient->setConnectionParameter(QModbusDevice::SerialPortNameParameter,c.portName);
        m_modbusClient->setConnectionParameter(QModbusDevice::SerialBaudRateParameter,c.baudRate);
        m_modbusClient->setConnectionParameter(QModbusDevice::SerialDataBitsParameter, QSerialPort::Data8);
        m_modbusClient->setConnectionParameter(QModbusDevice::SerialStopBitsParameter, QSerialPort::OneStop);
        m_modbusClient->setConnectionParameter(QModbusDevice::SerialParityParameter, QSerialPort::NoParity);
    }
    else return;

    m_modbusClient->setTimeout(800);
    const int sess = m_sessionId;
    connect(m_modbusClient,&QModbusDevice::errorOccurred,this,[=](QModbusDevice::Error err){
        if (sess != m_sessionId) return;
        if (err == QModbusDevice::NoError) return;
    });
    connect(m_modbusClient,&QModbusDevice::stateChanged,this,&DeviceTransport::onStateChanged);
    m_modbusClient->connectDevice();
}

void DeviceTransport::setTaskParam(TaskConfig t)
{
    slaveID       = t.slaveId;
    start_address = t.startAddress;
    m_quantity    = t.quantity;
    function_code = t.functionCode;
    scale         = t.scale;
    alarm_limit   = t.alarm_limit;
}

void DeviceTransport::onReconnectTimeout()
{
    if (!m_modbusClient) { m_reconnectTimer.stop(); return; }
    m_reconnectCount++;
    if (m_reconnectCount > 10) {
        m_reconnectTimer.stop();
        m_isbusy = false;
        emit fail_disconnected(m_deviceId); // 【修改】
        return;
    }
    m_modbusClient->connectDevice();
}

void DeviceTransport::writeHoldingRegister(int targetSlave,int addr, int value)
{
    if(!m_modbusClient || m_modbusClient->state() != QModbusDevice::ConnectedState) {
        emit write_failed(m_deviceId, addr, "未连接"); // 【修改】
        return;
    }
    if(m_isbusy) {
        emit write_failed(m_deviceId, addr, "总线忙，请稍后再试"); // 【修改】
        return;
    }

    const quint16 regvalue = static_cast<quint16>(value);
    QModbusDataUnit unit(QModbusDataUnit::HoldingRegisters,addr,QVector<quint16>{regvalue});
    QModbusReply *reply = m_modbusClient->sendWriteRequest(unit,targetSlave);
    if(!reply) {
        emit write_failed(m_deviceId, addr, m_modbusClient->errorString()); // 【修改】
        return;
    }
    m_isbusy = true;

    connect(reply,&QModbusReply::finished,this,[=](){
        if(reply->error() != QModbusDevice::NoError) {
            emit write_failed(m_deviceId, addr, reply->errorString()); // 【修改】
        }
        else {
            emit write_success(m_deviceId, addr, regvalue); // 【修改】
        }
        reply->deleteLater();
        m_isbusy = false;
    });
}
