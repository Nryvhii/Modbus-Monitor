#include "devicetransport.h"

#include <QCoreApplication>

DeviceTransport::DeviceTransport(QObject *parent) : QObject(parent)
{
    m_reconnectTimer.setInterval(2000);
    connect(&m_reconnectTimer, &QTimer::timeout, this, &DeviceTransport::onReconnectTimeout);
}

void DeviceTransport::onStateChanged(QModbusDevice::State state)
{
    qDebug() << "当前连接状态:" << state;
    if(state == QModbusDevice::ConnectedState){
        m_reconnectTimer.stop();
        m_reconnectCount = 0;
        qDebug() << "连接成功" ;
        emit success_connected();
    }
    else if (state == QModbusDevice::UnconnectedState) {
        qDebug() << "连接断开";
        m_isbusy = false; // 【关键修复】断线时强制释放忙标志，防止死锁
        emit fail_disconnected();
        if (m_reconnectCount < 3 && !m_reconnectTimer.isActive()) {
            m_reconnectCount++; // 👈 在这里加 1
            m_reconnectTimer.start(2000);
        } else if (m_reconnectCount >= 3) {
            qWarning() << "重连达到上限，彻底放弃！";
        }
    }
}

void DeviceTransport::readHoldingRegisters()
{
    if (!m_modbusClient || m_modbusClient->state() != QModbusDevice::ConnectedState) {
        return;
    }

    if(m_isbusy){
        qDebug() << "现在有请求正在进行无法查询";
        return;
    }
    QModbusDataUnit readUnit(QModbusDataUnit::HoldingRegisters,start_address,m_quantity);
    QModbusReply *reply = m_modbusClient->sendReadRequest(readUnit,slaveID);
    if(!reply){
        qDebug() << "读取请求失败，原因:" << m_modbusClient->errorString();
        return;
    }
    m_isbusy = true;
    QTimer::singleShot(1500, this, [this](){
        if (m_isbusy) {
            qWarning() << "触发看门狗：请求超时，强制断开！";
            m_isbusy = false;
        }
    });
    connect(reply, &QModbusReply::finished, this, [=](){
        onReadFinished(reply);
    });
}

void DeviceTransport::onReadFinished(QModbusReply *reply)
{

    if(!reply)
    {
        m_isbusy = false;
        return;
    }
    if(reply->error() != QModbusDevice::NoError){
        qDebug() << "读取应答错误,原因:" << reply->errorString();
        reply->deleteLater();
        m_isbusy = false;
        return;
    }

    const QModbusDataUnit unit = reply->result();
    int start_addr = unit.startAddress();
    QList<int> values;
    values.reserve(unit.valueCount());
    for(int i = 0; i < unit.valueCount(); i++){
        values.append(static_cast<int>(unit.value(i)));
    }
    emit sendreply(start_addr,values);
    reply->deleteLater();
    m_isbusy = false;
}

void DeviceTransport::startconnect(ConnectionConfig c)
{   
    if (m_modbusClient) {
        QModbusClient *old = m_modbusClient;
        m_modbusClient = nullptr; // 先摘指针，任何槽都拿不到旧对象
        disconnect(old, nullptr, this, nullptr); // 剪断：以 old 为发送者、指向 this 的全部连接
        old->disconnectDevice();
        old->deleteLater(); // 这行才是真的从对象树上摘掉
    }
    m_sessionId++;
    m_reconnectCount = 0;
    m_isbusy = false;
    if( c.typeStr == "tcp"){
        m_modbusClient = new QModbusTcpClient(this);
        m_modbusClient->setConnectionParameter(QModbusDevice::NetworkAddressParameter,c.ip);
        m_modbusClient->setConnectionParameter(QModbusDevice::NetworkPortParameter,c.port);
    }
    else if(c.typeStr == "rtu"){
        m_modbusClient = new QModbusRtuSerialMaster(this);
        m_modbusClient->setConnectionParameter(QModbusDevice::SerialPortNameParameter,c.portName);
        m_modbusClient->setConnectionParameter(QModbusDevice::SerialBaudRateParameter,c.baudRate);
        // RTU 必须配齐这几项，否则一连就超时/CRC错
        m_modbusClient->setConnectionParameter(QModbusDevice::SerialDataBitsParameter, QSerialPort::Data8);
        m_modbusClient->setConnectionParameter(QModbusDevice::SerialStopBitsParameter, QSerialPort::OneStop);
        m_modbusClient->setConnectionParameter(QModbusDevice::SerialParityParameter, QSerialPort::NoParity);        
    }
    else {
        qWarning() << "未知连接类型:" << c.typeStr << "，本次不发起连接";
        m_isbusy = false;
        return;
    }
    m_modbusClient->setTimeout(800);
    const int sess = m_sessionId;
    connect(m_modbusClient,&QModbusDevice::errorOccurred,this,[=](QModbusDevice::Error err){
        if (sess != m_sessionId) return; // 本次会话已作废
        if (err == QModbusDevice::NoError) return; // 状态恢复正常也会发一次
        qWarning() << "Modbus错误:" << m_modbusClient->errorString();
    });
    //     /////////////////////////////////////////////////////
    connect(m_modbusClient,&QModbusDevice::stateChanged,this,&DeviceTransport::onStateChanged);//有问题明天来解决
    m_modbusClient->connectDevice();
    //     /////////////////////////////////////////////////////
}

void DeviceTransport::setTaskParam(TaskConfig t)
{
    slaveID       = t.slaveId;
    start_address = t.startAddress;
    m_quantity    = t.quantity;
}


void DeviceTransport::onReconnectTimeout()
{
    if (!m_modbusClient) { m_reconnectTimer.stop(); return; }
    if (++m_reconnectCount > 10) {
        m_reconnectTimer.stop();
        m_isbusy = false;
        emit fail_disconnected();
        qWarning() << "重连 10 次仍失败，停止重试";
        return;
    }
    m_modbusClient->connectDevice();
}
