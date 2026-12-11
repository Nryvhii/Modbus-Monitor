#include "jsonparser.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDebug>

JsonParser::JsonParser(QObject *parent) : QObject(parent)
{

}

bool JsonParser::parseConfig(const QString &filePath,QVector<ConnectionConfig> &conns, QVector<TaskConfig> &tasks)
{
    QFile file(filePath);
    //打开文件
    if(!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        m_lastError = "无法打开配置文件" + filePath;
        qWarning() << m_lastError;
        return false;
    }

    //读取解析
    QByteArray jsonData = file.readAll();
    file.close();
    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(jsonData,&parseError);

    //检查语法错误
    if(parseError.error != QJsonParseError::NoError) {
        m_lastError  = QString("Json  解析失败: %1 (位置:%2)").arg(parseError.errorString()).arg(parseError.offset);
        qWarning() << m_lastError;
        return false;
    }
    if(!doc.isObject()) {
        m_lastError = "Json 根节点不是对象";
        qWarning() << m_lastError;
        return false;
    }

    QJsonObject rootObj = doc.object();
    //解析connection
    QJsonArray connArray = rootObj["connections"].toArray();
    for(const QJsonValue &val : connArray) {
        QJsonObject o = val.toObject();
        ConnectionConfig c;
        c.id = o["id"].toString();
        c.device_id = o["device_id"].toInt();
        c.typeStr = o["type"].toString();

        if(c.typeStr == "tcp") {
            c.type = 0;
            c.ip = o["ip"].toString();
            c.port = o["port"].toInt();
        }
        else if(c.typeStr == "rtu") {
            c.type = 1;
            c.portName = o["port_name"].toString();
            c.baudRate = o["baud_rate"].toInt(9600);
            c.dataBits = o["data_bits"].toInt(8);
            c.parity   = o["parity"].toString("None");
            c.stopBits = o["stop_bits"].toInt(1);
        }
        else {
            m_lastError = "未知的连接类型: " + c.typeStr;
            return false;
        }
        conns.append(c);
    }
    //任务配置
    QJsonArray taskArray = rootObj["tasks"].toArray();
    if(taskArray.isEmpty()) {
        m_lastError = "配置文件中没有 tasks 数组或为空";
        qWarning() << m_lastError;
        return false;
    }
    for(const QJsonValue &val : taskArray) {
        QJsonObject o = val.toObject();
        TaskConfig t;
        t.name         = o["name"].toString("未命名任务");
        t.connectionId = o["connection_id"].toString();          // 指回所属连接
        t.slaveId      = o["slave_id"].toInt(1);
        t.startAddress = o["start_address"].toInt(0);
        t.quantity     = o["quantity"].toInt(1);
        t.functionCode = o["function_code"].toInt(3);
        t.intervalMs   = o["interval_ms"].toInt(1000);
        t.scale        = o["scale"].toDouble(0.1);
        t.alarm_limit  = o["alarm_limit"].toDouble(0.1);
        // 校验：quantity 有协议上限，0 或超限都是无效配置
        if (t.quantity <= 0 || t.quantity > 125) {
            m_lastError = QString("任务 [%1] 的 quantity 非法: %2 (有效范围 1~125)")
                              .arg(t.name).arg(t.quantity);
            qWarning() << m_lastError;
            return false;
        }
        // 校验：connection_id 必须能在 conns 里找到，否则这任务无处可去
        bool matched = false;
        for (const ConnectionConfig &c : conns) {
            if (c.id == t.connectionId) { matched = true; break; }
        }
        if (!matched) {
            m_lastError = QString("任务 [%1] 引用了不存在的连接: %2")
                              .arg(t.name).arg(t.connectionId);
            qWarning() << m_lastError;
            return false;
        }
        tasks.append(t);
    }
    if (conns.isEmpty()) {
        m_lastError = "配置文件中没有 connections 数组或为空";
        qWarning() << m_lastError;
        return false;
    }
    return true;

}

QString JsonParser::getLastError() const
{
    return m_lastError;
}

bool JsonParser::loadWriteConfig(const QString &path,QVector<WriteConfig> &writelist)
{
    writelist.clear();
    m_lastError.clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        m_lastError = "无法打开配置文件" +path;
        qWarning() << m_lastError;
        return false;
    }
    QJsonParseError pe;
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &pe);
    file.close();
    if (pe.error != QJsonParseError::NoError) {
        m_lastError  = QString("Json  解析失败: %1 (位置:%2)").arg(pe.errorString()).arg(pe.offset);
        qWarning() << m_lastError;
        return false;
    }
    if (!doc.isObject() || !doc.object().value("writes").isArray()) {
        m_lastError = "Json 根节点不是对象";
        qWarning() << m_lastError;
        return false;
    }
    QJsonObject rootObj = doc.object();
    QJsonArray WriteArray = rootObj["writes"].toArray();
    for(const QJsonValue &val : WriteArray) {
        QJsonObject o = val.toObject();
        WriteConfig w;
        w.label        = o.value("label").toString();
        w.connectionId = o.value("connection_id").toString();
        w.slaveId      = o.value("slave_id").toInt(1);
        w.address      = o.value("address").toInt(-1);
        w.value        = o.value("value").toInt(0);
        w.min          = o.value("min").toInt(0);
        w.max          = o.value("max").toInt(65535);
        w.dangerous    = o.value("is_dangerous").toBool(false);
        w.isBitfield   = o.value("is_bitfield").toBool(false);
        w.bitIndex     = o.value("bit_index").toInt(0);
        if (w.label.isEmpty())
            w.label = QString("写入%1").arg(writelist.size() + 1);

        if (w.address < 0 || w.address > 65535) {
            m_lastError = QString("写入动作「%1」的 address 非法: %2")
                              .arg(w.label).arg(w.address);
            qWarning() << m_lastError;
            return false;
        }
        if (w.isBitfield) {
            if (w.value != 0 && w.value != 1) {
                m_lastError = QString("「%1」是位写，value 只能是 0 或 1，当前: %2")
                                  .arg(w.label).arg(w.value);
                qWarning() << m_lastError;
                return false;
            }
        } else {
            if (w.value < w.min || w.value > w.max) {
                m_lastError = QString("「%1」的默认值 %2 超出区间 [%3, %4]")
                                  .arg(w.label).arg(w.value).arg(w.min).arg(w.max);
                qWarning() << m_lastError;
                return false;
            }
        }
        writelist.append(w);
    }
    if(writelist.isEmpty()) {
        m_lastError = "writes 数组为空，没有任何可写动作";
        qWarning() << m_lastError;
        return false;
    }
    return true;
}
