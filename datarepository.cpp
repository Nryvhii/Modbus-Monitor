#include "datarepository.h"

DataRepository::DataRepository(QObject *parent) : QObject(parent)
{
    db = QSqlDatabase::addDatabase("QMYSQL");
    db.setHostName("127.0.0.1");
    db.setPort(3306);
    db.setUserName("root");
    db.setPassword("4561239");
    db.setDatabaseName("modbus-test");
    bool openOk = db.open();
    if(!openOk) qDebug() <<"数据库打开失败:"<< db.lastError().text();
    else qDebug() <<"数据库打开成功";

}

void DataRepository::DataInsert(int startAddress, const QList<int> &values)
{
    QDateTime sampletime = QDateTime::currentDateTime();
    int total = values.count();
    int addr = startAddress;
    //数据库事务操作
    QSqlQuery query(db);
    bool tranok = query.exec("START TRANSACTION");
    if(!tranok){
        qDebug() << "开启事务失败:" << db.lastError().text();
        return;
    }
    QString sql = QString("INSERT INTO temp_data(sample_time,reg_index,reg_value) VALUES(?,?,?)");
    query.prepare(sql);
    bool allsuccess = true;
    for(int i = 0; i < total; i++){
        query.bindValue(0,sampletime);
        query.bindValue(1,addr + i);
        query.bindValue(2,values.value(i));
        if(!query.exec()){
            qDebug() << "单条插入失败:" << query.lastError().text();
            allsuccess = false;
            break;
        }
    }
    if(allsuccess == true) db.commit();
    else{
        db.rollback();
        qDebug() << "事务回滚，本轮数据全部放弃入库";
    }
}

void DataRepository::Select_History(QDateTime start,QDateTime end,int index)
{
    QString sql = QString("SELECT sample_time,reg_value FROM temp_data WHERE reg_index = ? AND sample_time BETWEEN ? AND ? ORDER BY sample_time ASC");
    QSqlQuery query;
    QList<int> value_list;
    QList<double> time_list;
    query.prepare(sql);
    query.bindValue(0,index);
    query.bindValue(1,start);
    query.bindValue(2,end);
    bool ret = query.exec();
    if(!ret){
        qDebug() << "查询出错" << query.lastError().text();;
        return;
    }
    while (query.next()) {
        QVariant v = query.value("sample_time");
        QDateTime t = v.toDateTime();
        if (!t.isValid()) {
            t = QDateTime::fromString(v.toString(), "yyyy-MM-dd hh:mm:ss");
            t.setTimeSpec(Qt::LocalTime);   //  明确指定本地时区
    }
        int value = query.value("reg_value").toInt();
        double time = t.toSecsSinceEpoch();
        value_list.append(value);
        time_list.append(time);
    }
    emit send_history_list(value_list,time_list);
}

void DataRepository::export_tabel(QDateTime start, QDateTime end,int index,QString filepath)
{
    QString sql = QString("SELECT sample_time,reg_value FROM temp_data WHERE reg_index = ? AND sample_time BETWEEN ? AND ? ORDER BY sample_time ASC");
    QSqlQuery query;
    query.prepare(sql);
    query.bindValue(0,index);
    query.bindValue(1,start);
    query.bindValue(2,end);
    bool ret = query.exec();
    if(!ret){
        qDebug() << "查询出错" << query.lastError().text();;
        return;
    }
    QFile file(filepath);
    if(!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        emit fail_open();
        return;
    }
    file.write("\xEF\xBB\xBF");
    file.write(QString("采样时间,寄存器值\n").toUtf8());
    while(query.next()){
          QString time = query.value("sample_time").toDateTime().toString("yyyy-MM-dd hh:mm:ss");
          int value = query.value("reg_value").toInt();
          file.write(QString("%1,%2\n").arg(time).arg(value).toLocal8Bit());
    }
    file.close();
    emit success_export(filepath);

}
