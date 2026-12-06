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
