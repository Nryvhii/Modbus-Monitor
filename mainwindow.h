#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QDebug>
#include <QLabel>
#include <QTimer>
#include <QThread>
#include "monitor.h"
#include "qcustomplot.h"
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QDateTime>
#include <QMessageBox>
#include "devicetransport.h"
#include "datarepository.h"
#include "alarmengine.h"
#include "jsonparser.h"
#include "ConfigStructs.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();


private slots:            
    void drawhistory(QList<int> value_list,QList<double> time_list);

    void on_pushButton_clicked();

    void on_exportcsv_clicked();

    void on_SetMonitor_clicked();

    void onReadFinished(int addr,QList<int> unit);

    void initconfig();

signals:
    void sendreply(QModbusReply *reply);
    void senddate(QDateTime start,QDateTime end,int index);
    void sendconnect(ConnectionConfig c);
    void sendexport(QDateTime start,QDateTime end,int index,QString filepath);
    void send_iswarn_data(int value);
    void send_task_param(TaskConfig t);

private:
    Ui::MainWindow *ui;
    QLabel *m_status;
    QTimer *m_timer;
    int m_xpoint = 0;
    QSqlDatabase db;
    QLabel *alarm;
    DeviceTransport *m_transport;
    DataRepository *m_datarepository;
    AlarmEngine *m_alarmengine;
    QVector<ConnectionConfig> m_connconfigs;
    QVector<TaskConfig> m_tasklist;



};
#endif // MAINWINDOW_H
