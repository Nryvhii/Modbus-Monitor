#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QDebug>
#include <QLabel>
#include <QTimer>
#include <QMap>
#include "qcustomplot.h"
#include "devicetransport.h"
#include "datarepository.h"
#include "alarmengine.h"
#include "jsonparser.h"
#include "ConfigStructs.h"
#include "WriteConfig.h"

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
    void on_SetMonitor_clicked(); // 单设备原有连接
    void on_Config_connect_clicked(); // 【新增】一键多设备连接
    void on_StartWrite_clicked();
    void initconfig();

    // 【新增】数据回调、状态回调、SpinBox切换槽
    void onReadFinished(int devId, int addr, QList<int> unit,double scale,double alarm_limit);
    void onDevConnected(int devId);
    void onDevDisconnected(int devId);
    void on_Picture_device_selection_valueChanged(int arg1);

signals:
    void senddate(int deviceid,QDateTime start,QDateTime end,int index);
    void sendconnect(ConnectionConfig c);
    void sendexport(int deviceid,QDateTime start,QDateTime end,int index,QString filepath);
    void send_iswarn_data(int value,double alarm_limit);
    void send_task_param(TaskConfig t);
    void start_write(int targetSlave,int addr,int value);

private:
    Ui::MainWindow *ui;
    QLabel *m_status;
    QLabel *alarm;
    int m_xpoint = 0;

    // 单设备保留
    DeviceTransport *m_transport;
    QTimer *m_timer;

    // 【新增】一键连接容器
    QMap<int, DeviceTransport*> m_batchTransports;
    QMap<int, QTimer*> m_batchTimers;
    int m_currentViewDevId = -1;

    DataRepository *m_datarepository;
    AlarmEngine *m_alarmengine;
    QVector<ConnectionConfig> m_connconfigs;
    QVector<TaskConfig> m_tasklist;
    QVector<WriteConfig> m_writelist;
    int m_writeslaveID = 1;
    bool m_isAutoScroll = true;

    QList<DbCacheItem> m_dbCache; // 缓存池
    QTimer *m_dbTimer;            // 入库定时器

    // UI 合并刷新相关
    QTimer *m_uiTimer;               // UI 刷新定时器
    double m_latestChartValue = 0.0; // 暂存最新的曲线值
    QList<int> m_latestTableData;    // 暂存最新的表格数据
    int m_latestStartAddr = 0;       // 暂存最新的起始地址
    bool m_hasNewData = false;       // 是否有新数据待刷新
    double m_scale = 0.1;
};

#endif // MAINWINDOW_H
