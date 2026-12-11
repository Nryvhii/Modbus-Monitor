#ifndef WRITECONFIG_H
#define WRITECONFIG_H

#include <QString>
#include <QMetaType>

// 一条“写寄存器”动作 = 界面上一个按钮
struct WriteConfig{
    QString label;          // 按钮文字："启动"/"停止"/"急停复位"
    QString connectionId;   // 走哪条连接，对应 config.json 的 connections[].id
    int slaveId;            // 写到哪个从站
    int address;            // 写到哪个保持寄存器
    int value;              // 默认写入值，UI 可覆盖
    int min;                // 本地校验下限
    int max;                // 本地校验上限
    bool dangerous;         // true：按钮标红 + 弹二次确认
    bool isBitfield;        // true：位写（要读改写）；false：整字直写
    int bitIndex;           // 仅 isBitfield=true 有效，0~15
};

Q_DECLARE_METATYPE(WriteConfig)

#endif // WRITECONFIG_H
