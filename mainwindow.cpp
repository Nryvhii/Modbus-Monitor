#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QSerialPortInfo>
#include <QMessageBox>

MainWindow::MainWindow(QWidget *parent)
: QMainWindow(parent)
, ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    // 初始化 UI (保持你的原代码)
    connect(ui->choose_connect, QOverload<int>::of(&QComboBox::currentIndexChanged), ui->SetConnect, &QStackedWidget::setCurrentIndex);
    ui->Portcombo->addItem(0,"默认");
    ui->Baudratecombo->insertItem(0, "默认");
    for (const QSerialPortInfo &info : QSerialPortInfo::availablePorts()) {
        ui->Portcombo->addItem(info.portName());
    }
    ui->Baudratecombo->addItems({"9600", "19200", "38400", "57600", "115200"});

    initconfig();
    m_datarepository = new DataRepository(this);
    m_alarmengine = new AlarmEngine(this);

    // 单设备对象
    m_transport = new DeviceTransport(this);
    m_timer = new QTimer(this);

    //数据库插入池操作
    m_dbTimer = new QTimer(this);
    connect(m_dbTimer, &QTimer::timeout, this, [=](){
    if (m_dbCache.isEmpty()) return; // 没数据就不写
    // 调用 DataRepository 的批量插入函数
    m_datarepository->BatchInsert(m_dbCache);
    m_dbCache.clear(); // 写完后清空缓存
});
    m_dbTimer->start(2000); // 每 2 秒写一次数据库
    //ui操作
    m_uiTimer = new QTimer(this);
    connect(m_uiTimer, &QTimer::timeout, this, [=](){
        // 如果没有新数据，直接返回，什么都不做
        if (!m_hasNewData) return;
        //1. 画图
        int maxcount = 30;
        if(ui->CustomPlot->graph(0)->dataCount() >= maxcount){
            ui->CustomPlot->graph(0)->data()->removeBefore(ui->CustomPlot->graph(0)->data()->at(1)->key);
        }
        ui->CustomPlot->graph(0)->addData(m_xpoint, m_latestChartValue);
        m_xpoint++; // 只有真正画图的时候，X 轴才往前走

        if (m_isAutoScroll) {
            ui->CustomPlot->xAxis->setRange(m_xpoint - 29, m_xpoint);
        }
        ui->CustomPlot->replot(QCustomPlot::rpQueuedReplot);

        // ========== 2. 填表 ==========
        int total = m_latestTableData.count();
        ui->tableWidget->setRowCount(total);
        for(int i = 0; i < total; i++){
            int reg_index = m_latestStartAddr + i;
            double reg_value = m_latestTableData.value(i) * m_scale;
            if(ui->tableWidget->item(i,0) == nullptr) ui->tableWidget->setItem(i,0,new QTableWidgetItem());
            if(ui->tableWidget->item(i,1) == nullptr) ui->tableWidget->setItem(i,1,new QTableWidgetItem());
            ui->tableWidget->item(i,0)->setText(QString::number(reg_index));
            ui->tableWidget->item(i,1)->setText(QString::number(reg_value));
        }
        // 刷新完了，标记重置
        m_hasNewData = false;
    });
    // 每 50 毫秒刷新一次 UI（即最高 20 帧/秒，既丝滑又不卡）
    m_uiTimer->start(50);

    //状态栏更新
    m_status = new QLabel(this);
    m_status->setPixmap(QPixmap(":/disconnected").scaled(20,20));
    ui->statusbar->addWidget(new QLabel("连接状态:"));
    ui->statusbar->addWidget(m_status);

    // ... (你的 QCustomPlot 初始化代码保持不变) ...
    ui->CustomPlot->addGraph();
    ui->CustomPlot->graph(0)->setPen(QPen(Qt::red));
    ui->CustomPlot->xAxis->setRange(0, 120);
    ui->CustomPlot->yAxis->setRange(0, 500);
    ui->CustomPlot->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom);
    ui->CustomPlot->axisRect()->setRangeDrag(Qt::Horizontal | Qt::Vertical);
    ui->CustomPlot->axisRect()->setRangeZoom(Qt::Horizontal | Qt::Vertical);

    ui->plotHistory->addGraph(); // 👈 没有这一句，graph(0) 就会越界崩溃！
    ui->plotHistory->graph(0)->setPen(QPen(Qt::blue, 2));

    // 👇 【关键修复】把历史曲线（plotHistory）的初始化加回来！
    QSharedPointer<QCPAxisTickerDateTime> dateTicker(new QCPAxisTickerDateTime);
    dateTicker->setDateTimeFormat("MM-dd HH:mm:ss");
    ui->plotHistory->xAxis->setTicker(dateTicker);
    ui->plotHistory->xAxis->setLabel("时间");
    ui->plotHistory->yAxis->setLabel("寄存器值");
    ui->plotHistory->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom);
    ui->plotHistory->axisRect()->setRangeDrag(Qt::Horizontal | Qt::Vertical);
    ui->plotHistory->axisRect()->setRangeZoom(Qt::Horizontal | Qt::Vertical);

    // ... (你的 TableWidget 初始化保持不变) ...
    QStringList header = {"寄存器","寄存器值"};
    ui->tableWidget->setHorizontalHeaderLabels(header);
    ui->tableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->exportcsv->setEnabled(false);

    // ... (你的报警 Label 初始化保持不变) ...
    alarm = new QLabel(ui->widget_up);
    alarm->setText("⚠ 报警：当前值过高");
    alarm->setAlignment(Qt::AlignCenter);
    alarm->setStyleSheet("QLabel { background-color: rgba(255, 59, 48, 220); color: white; font-size: 16px; font-weight: bold; border-radius: 6px; }");
    alarm->setGeometry(100,50,300,40);
    alarm->hide();

    // =================== 信号槽连接 ===================
    // 1. 单设备（兼容你原来的）
    connect(m_timer, &QTimer::timeout, m_transport, &DeviceTransport::readHoldingRegisters);
    connect(this, &MainWindow::sendconnect, m_transport, &DeviceTransport::startconnect);
    connect(this, &MainWindow::send_task_param, m_transport, &DeviceTransport::setTaskParam);
    connect(this, &MainWindow::start_write, m_transport, &DeviceTransport::writeHoldingRegister);

    // 【修改】单设备的回调也接入新的多设备回调函数
    connect(m_transport, &DeviceTransport::success_connected, this, &MainWindow::onDevConnected);
    connect(m_transport, &DeviceTransport::fail_disconnected, this, &MainWindow::onDevDisconnected);
    connect(m_transport, &DeviceTransport::sendreply, this, &MainWindow::onReadFinished);
    connect(m_transport, &DeviceTransport::sendreply, this, [=](int id, int addr, QList<int> vals){
        m_dbCache.append({id, addr, vals});
    });

    // 2. 公共的查库、写库、报警连接
    connect(this, &MainWindow::senddate, m_datarepository, &DataRepository::Select_History);
    connect(m_datarepository, &DataRepository::send_history_list, this, &MainWindow::drawhistory);
    connect(this, &MainWindow::sendexport, m_datarepository, &DataRepository::export_tabel);
    connect(m_datarepository, &DataRepository::fail_open, this, [=](){ QMessageBox::critical(this,"警告","文件无法打开"); });
    connect(m_datarepository, &DataRepository::success_export, this, [=](QString filepath){ QMessageBox::information(this, "成功", "数据已导出到:\n" + filepath); });
    connect(this, &MainWindow::send_iswarn_data, m_alarmengine, &AlarmEngine::iswarn);
    connect(m_alarmengine, &AlarmEngine::send_safe, this, [=](){
        if(ui->tableWidget->item(0,0)) ui->tableWidget->item(0,0)->setBackgroundColor(QColor("#19232D"));
        if(ui->tableWidget->item(0,1)) ui->tableWidget->item(0,1)->setBackgroundColor(QColor("#19232D"));
        alarm->hide();
    });
    connect(m_alarmengine, &AlarmEngine::send_warn, this, [=](){
        if(ui->tableWidget->item(0,0)) ui->tableWidget->item(0,0)->setBackgroundColor(Qt::red);
        if(ui->tableWidget->item(0,1)) ui->tableWidget->item(0,1)->setBackgroundColor(Qt::red);
        alarm->show();
    });

    connect(m_transport, &DeviceTransport::write_success, this, [=](int devId, int addr, int val){
        ui->statusbar->showMessage(QString("[%1] 已写入 寄存器 %2 = %3").arg(devId).arg(addr).arg(val));

        // 👇 把你原来的高亮逻辑加回来！
        for(int r = 0; r < ui->tableWidget->rowCount(); r++) {
            QTableWidgetItem *itemAddr = ui->tableWidget->item(r, 0);
            if (itemAddr && itemAddr->text().toInt() == addr
                && ui->tableWidget->item(r, 1)) {
                ui->tableWidget->item(r, 1)->setBackgroundColor(QColor("#2E7D32"));
            }
        }
    });

    connect(m_transport, &DeviceTransport::write_failed, this, [=](int devId, int addr, QString reason){
        ui->statusbar->showMessage(QString("[%1] 写入 寄存器 %2 失败：%3").arg(devId).arg(addr).arg(reason), 5000);
    });

    // 3. 【新增】SpinBox 切换控制
    connect(ui->Picture_device_selection, QOverload<int>::of(&QSpinBox::valueChanged), this, &MainWindow::on_Picture_device_selection_valueChanged);

    // 鼠标按下时，关闭自动滚动
    connect(ui->CustomPlot, &QCustomPlot::mousePress, this, [=](){
        m_isAutoScroll = false;
    });
    // 鼠标松开时，重新开启自动滚动
    connect(ui->CustomPlot, &QCustomPlot::mouseRelease, this, [=](){
        m_isAutoScroll = true;
    });
}

MainWindow::~MainWindow()
{
    if(m_timer) m_timer->stop();
    for(auto t : m_batchTimers) t->stop();
    delete ui;
}

    //数据回调
void MainWindow::onReadFinished(int devID, int addr, QList<int> unit, double scale, double alarm_limit)
{
    // 拦截非当前设备的数据
    if (unit.isEmpty() || devID != m_currentViewDevId) return;
    m_latestChartValue = unit.value(0) * scale; // 记录画图用的值
    m_latestTableData = unit;                   // 记录表格用的数据
    m_latestStartAddr = addr;                   // 记录起始地址
    m_scale = scale;                     // 记录当前的缩放系数 (表格里要用)
    m_hasNewData = true;                        // 告诉定时器有新数据了
    // 只有报警是实时的，继续发信号
    emit send_iswarn_data(m_latestChartValue, alarm_limit);
}

void MainWindow::onDevConnected(int devId)
{
    // 如果是一键连接里的设备，启动它的专属定时器
    if (m_batchTimers.contains(devId)) {
        m_batchTimers[devId]->start(500);
    }

    else if (devId == m_currentViewDevId) {
        m_timer->start(500);
    }

    if (devId == m_currentViewDevId) {
        m_status->setPixmap(QPixmap(":/connected").scaled(20,20));
    }
}

void MainWindow::onDevDisconnected(int devId)
{
    if (m_batchTimers.contains(devId)) {
        m_batchTimers[devId]->stop();
    }

    else if (devId == m_currentViewDevId) {
        m_timer->stop();
    }

    if (devId == m_currentViewDevId) {
        m_status->setPixmap(QPixmap(":/disconnected").scaled(20,20));
    }
}

void MainWindow::on_Picture_device_selection_valueChanged(int arg1)
{
    m_currentViewDevId = arg1;

    // 清空旧图，避免串台
    ui->CustomPlot->graph(0)->data()->clear();
    ui->CustomPlot->replot();
    m_xpoint = 0;
}

void MainWindow::initconfig()
{
    JsonParser parser;
    if (parser.parseConfig(":/config/config/config.json",m_connconfigs, m_tasklist)) {

        for (const auto &c : m_connconfigs) {
            qDebug() << "连接:" << c.id << "类型:" << c.typeStr
                     << "参数:" << (c.type == 0
                            ? c.ip + ":" + QString::number(c.port)
                            : c.portName + "@" + QString::number(c.baudRate));
        }
        for (const auto &t : m_tasklist) {
            qDebug() << "任务:" << t.name << "从站" << t.slaveId
                     << "起始" << t.startAddress << "数量" << t.quantity;
        }
        // 这里不发 sendid、不连接 —— 连接和采集都放到"开始检测"
    }
    else {
        QMessageBox::critical(this, "配置错误",
            "配置文件加载失败：\n" + parser.getLastError());
    }
    if (!parser.loadWriteConfig(":/config/config/Write.json", m_writelist))
            QMessageBox::critical(this, "写入配置错误", parser.getLastError());
}
void MainWindow::drawhistory(QList<int> value_list,QList<double> time_list)
{
    ui->plotHistory->graph(0)->data()->clear();
    if(value_list.isEmpty()){
        ui->plotHistory->replot();
        ui->exportcsv->setEnabled(false);
        return;
    }
    QVector<double> keys(time_list.begin(),time_list.end());
    QVector<double> vals;
    vals.reserve(value_list.size());
    for(int i : value_list) vals.append(i);
    ui->plotHistory->graph(0)->addData(keys,vals);
    ui->plotHistory->xAxis->rescale(true);
    ui->plotHistory->yAxis->rescale(true);

    ui->plotHistory->replot();
    ui->exportcsv->setEnabled(true);

}


void MainWindow::on_pushButton_clicked()
{
    QDateTime starttime = ui->dateTimeStart->dateTime();
    QDateTime endtime = ui->dateTimeEnd->dateTime();
    int index = ui->spinRegIndex->value();

    emit senddate(ui->device_history->value(),starttime,endtime,index);
}

void MainWindow::on_exportcsv_clicked()
{

    QString filepath = QFileDialog::getSaveFileName(this,"保存位置","D:\\2026code\\Demo\\ModbusTcpDemo\\数据存放\\新建文本.csv","csv 文件(*.csv)");
    if(filepath.isEmpty()) return;
    QDateTime starttime = ui->dateTimeStart->dateTime();
    QDateTime endtime = ui->dateTimeEnd->dateTime();
    int index = ui->spinRegIndex->value();
    emit sendexport(ui->device_history->value(), starttime, endtime, index, filepath);
}

void MainWindow::on_SetMonitor_clicked()
{
    // 把多设备全部干掉
    for (auto t : m_batchTimers) { t->stop(); t->deleteLater(); }
    m_batchTimers.clear();
    for (auto t : m_batchTransports) { t->disconnect(); t->deleteLater(); }
    m_batchTransports.clear();

    if (m_timer->isActive()) {
        m_timer->stop();
        qDebug() << "【主界面】检测到点击，强制停止旧的定时器";
    }

    if (m_connconfigs.isEmpty() || m_tasklist.isEmpty()) {
       QMessageBox::warning(this, "提示", "没有可用的连接或任务配置");
       return;
    }

    // 👇 核心改变：去 UI 上的 SpinBox 拿要连接的设备号！
    int targetDevID = ui->device_ID->value();

    ConnectionConfig c;
    bool foundConn = false;

    // 遍历所有的配置，找到 device_id 匹配的那一个
    for (const auto &conn : m_connconfigs) {
        if (conn.device_id == targetDevID) {
            c = conn;
            foundConn = true;
            break;
        }
    }

    if (!foundConn) {
        QMessageBox::warning(this, "提示", "配置文件中找不到设备ID: " + QString::number(targetDevID));
        return;
    }

    // 如果你还想在这个界面上支持手动修改 IP 或 串口（覆盖 JSON 的默认值）
    // 必须根据 c.typeStr 来判断，而不是下拉框的 index
    if (c.typeStr == "tcp") {
        if (!ui->SetIP->text().trimmed().isEmpty())
            c.ip = ui->SetIP->text().trimmed();
        if (!ui->SetPort->text().trimmed().isEmpty())
            c.port = ui->SetPort->text().toInt();
    } else if (c.typeStr == "rtu") {
        if (ui->Portcombo->currentIndex() != 0)
            c.portName = ui->Portcombo->currentText();
        if (ui->Baudratecombo->currentIndex() != 0)
            c.baudRate = ui->Baudratecombo->currentText().toInt();
    }

    // ---- 找这个设备对应的任务 ----
    int taskIdx = -1;
    for (int i = 0; i < m_tasklist.size(); ++i) {
        if (m_tasklist.at(i).connectionId == c.id) {
            taskIdx = i;
            ui->spinSlaveId->setValue(m_tasklist.at(taskIdx).slaveId); // 顺便更新界面的从站号
            break;
        }
    }

    if (taskIdx < 0) {
        QMessageBox::warning(this, "提示", QString("连接 [%1] 下没有任务").arg(c.id));
        return;
    }

    // 绑定并连接
    m_transport->setDevId(c.device_id);       // 传 int ID
    m_currentViewDevId = c.device_id;         // 锁定视图
    ui->Picture_device_selection->setValue(c.device_id); // 让下面那个 SpinBox 自动跳过去

    emit send_task_param(m_tasklist.at(taskIdx));
    emit sendconnect(c);
}

void MainWindow::on_StartWrite_clicked()
{
    int addr;
    int value = 0;
    int targetSlave = ui->spinSlaveId->value();
    addr = ui->AddrWrite->value();
    if(ui->ValueWrite->text().isEmpty()) {
        QVector<WriteConfig> matched;
        for (const WriteConfig &w : m_writelist) {
            if (w.address == addr) matched.append(w);
        }
        if (matched.isEmpty()) {
            QMessageBox::warning(this, "没有默认值",
                QString("地址 %1 不在 Write.json 里，请在值框填一个数").arg(addr));
            return;
        }
        if (matched.size() > 1) {
            QStringList list;
            for (const WriteConfig &w : matched)
                list << QString("%1=%2").arg(w.label).arg(w.value);
            QMessageBox::warning(this, "地址有歧义",
                QString("地址 %1 对应多个动作：\n%2\n请在值框明确输入要写的数")
                    .arg(addr).arg(list.join("，")));
            return;
        }
        value = matched.first().value;
    }
    else {
        bool ok = false;
        value = ui->ValueWrite->text().toInt(&ok);
        if (!ok) {
            QMessageBox::warning(this, "格式错误", "值必须是整数");
            return;
        }

        // 如果这地址在配置里，就按它自己的区间校验
        for (const WriteConfig &w : m_writelist) {
            if (w.address != addr) continue;
            if (!w.isBitfield && (value < w.min || value > w.max)) {
                QMessageBox::warning(this, "超出范围",
                    QString("值 %1 不在「%2」的区间 [%3, %4]")
                        .arg(value).arg(w.label).arg(w.min).arg(w.max));
                return;
            }
            break;      // 只校验第一条匹配的即可
        }


}
    if (value < -32768 || value > 65535) {
        QMessageBox::warning(this, "值超范围",
            QString("值 %1 超出 16 位寄存器能表示的范围 (-32768 ~ 65535)").arg(value));
        return;
    }
    // 这是唯一一次"人眼看一眼地址"的机会，别省
    if (QMessageBox::question(this, "确认写入",
            QString("确定要往寄存器 %1 写入 %2 吗？").arg(addr).arg(value),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
        != QMessageBox::Yes) {
        return;
    }
    //int currentDevID = ui->device_ID->value();
    if (m_batchTransports.contains(targetSlave)) {
        // 如果是多设备，直接调用对应设备的写入函数，不走信号槽了
        m_batchTransports[targetSlave]->writeHoldingRegister(targetSlave, addr, value);
    }
    else {
        // 如果不在容器里（说明你是用单设备“开始检测”连上的），继续发信号给 m_transport
        emit start_write(targetSlave, addr, value);
    }
}

void MainWindow::on_Config_connect_clicked()
{
    // 👇 把单设备的定时器停掉，防止它和底层多设备抢数据
       if (m_timer->isActive()) m_timer->stop();

       // （注意：绝对不要写 m_transport->disconnect()，否则以后单设备就废了！）
       // 更不需要 new m_transport，它一直保持原样就行。

    // 1. 清空旧数据
       for (auto t : m_batchTimers) { t->stop(); t->deleteLater(); }
       m_batchTimers.clear();
       for (auto t : m_batchTransports) { t->disconnect(); t->deleteLater(); }
       m_batchTransports.clear();

       qDebug() << "开始一键批量连接...";
       int defaultSpinValue = ui->Picture_device_selection->value();

       // 2. 遍历 JSON 所有连接
       for (const auto &c : m_connconfigs) {
           TaskConfig task;
           bool hasTask = false;
           for (const auto &t : m_tasklist) {
               if (t.connectionId == c.id) {
                   task = t; hasTask = true; break;
               }
           }
           if (!hasTask) continue;

           // 3. 创建并发连接与定时器
           DeviceTransport *t = new DeviceTransport(this);
           t->setDevId(c.device_id);
           t->setTaskParam(task);
           QTimer *timer = new QTimer(this);

           m_batchTransports.insert(c.device_id, t);
           m_batchTimers.insert(c.device_id, timer);

           // 4. 绑定信号槽
           connect(timer, &QTimer::timeout, t, &DeviceTransport::readHoldingRegisters);
           connect(t, &DeviceTransport::success_connected, this, &MainWindow::onDevConnected);
           connect(t, &DeviceTransport::fail_disconnected, this, &MainWindow::onDevDisconnected);
           connect(t, &DeviceTransport::sendreply, this, &MainWindow::onReadFinished);
           // 入库
           connect(t, &DeviceTransport::sendreply, this, [=](int id, int addr, QList<int> vals){
               m_dbCache.append({id, addr, vals}); // 👈 改为丢进缓存
           });
           connect(t, &DeviceTransport::write_success, this, [=](int id, int addr, int val){
               // 如果不是当前界面选中的设备，就不在界面上弹提示和变色
               if (id != m_currentViewDevId) return;

               ui->statusbar->showMessage(QString("[%1] 已写入 寄存器 %2 = %3").arg(id).arg(addr).arg(val));

               for(int r = 0; r < ui->tableWidget->rowCount(); r++) {
                   QTableWidgetItem *itemAddr = ui->tableWidget->item(r, 0);
                   if (itemAddr && itemAddr->text().toInt() == addr
                       && ui->tableWidget->item(r, 1)) {
                       ui->tableWidget->item(r, 1)->setBackgroundColor(QColor("#2E7D32"));
                   }
               }
           });

           // 👇 多设备的写入失败回调
           connect(t, &DeviceTransport::write_failed, this, [=](int id, int addr, QString reason){
               if (id != m_currentViewDevId) return;
               ui->statusbar->showMessage(QString("[%1] 写入 寄存器 %2 失败：%3").arg(id).arg(addr).arg(reason), 5000);
           });
           // 5. 启动连接
           t->startconnect(c);

       }

       // 初始化一下当前视图
       on_Picture_device_selection_valueChanged(defaultSpinValue);
}
