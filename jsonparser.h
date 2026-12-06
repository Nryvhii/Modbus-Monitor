#ifndef JSONPARSER_H
#define JSONPARSER_H

#include <QObject>
#include <QString>
#include "ConfigStructs.h"

class JsonParser : public QObject
{
    Q_OBJECT
public:
    explicit JsonParser(QObject *parent = nullptr);

    //核心解析函数
    bool parseConfig(const QString &filePath,QVector<ConnectionConfig> &conns,QVector<TaskConfig> &tasks);
    //获取最后一次错误消息
    QString getLastError() const;

private:
    QString m_lastError;

signals:

};

#endif // JSONPARSER_H
