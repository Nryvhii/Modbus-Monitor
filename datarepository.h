#ifndef DATAREPOSITORY_H
#define DATAREPOSITORY_H

#include <QObject>
#include <QSqlDatabase>
#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>
#include <QDateTime>
#include <QVariant>
#include <QFile>
#include <QMutex>
#include "ConfigStructs.h"

class DataRepository : public QObject
{
    Q_OBJECT
public:
    explicit DataRepository(QObject *parent = nullptr);
    void Select_History(int deviceid,QDateTime start,QDateTime end,int index);
    void export_tabel(int deviceid,QDateTime start,QDateTime end,int index,QString filapath);
    void BatchInsert(const QList<DbCacheItem> &items);

signals:
    void send_history_list(QList<int> value_list,QList<double> time_list);
    void fail_open();
    void success_export(QString filepath);

private:
    QSqlDatabase db;
};

#endif // DATAREPOSITORY_H
