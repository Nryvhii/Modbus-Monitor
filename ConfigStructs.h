#ifndef CONFIGSTRUCTS_H
#define CONFIGSTRUCTS_H

#include <QString>
#include <QVector>
#include <QMetaType>
#include <QList>

struct ConnectionConfig{
    int device_id;
    QString id;
    int type;
    QString typeStr;


    //TCP用
    QString ip;
    int port;

    //RTU用
    QString portName;
    int baudRate;
    int dataBits;
    QString parity;
    int stopBits;
};

struct TaskConfig{
    QString name;
    QString connectionId;
    int slaveId;
    int startAddress;
    int quantity;
    int functionCode;
    int intervalMs;
    double scale;
    double alarm_limit;
};

struct DbCacheItem {
    int id;
    int addr;
    QList<int> vals;
};
// jsonparser.h  注册元类型（跨线程信号必需，同线程也强烈建议加上防埋雷）
Q_DECLARE_METATYPE(ConnectionConfig)
Q_DECLARE_METATYPE(TaskConfig)
#endif // CONFIGSTRUCTS_H
