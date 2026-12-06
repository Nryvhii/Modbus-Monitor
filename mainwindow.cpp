#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QSerialPortInfo>

MainWindow::MainWindow(QWidget *parent)
: QMainWindow(parent)
, ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    connect(ui->choose_connect,
        QOverload<int>::of(&QComboBox::currentIndexChanged),
        ui->SetConnect,
        &QStackedWidget::setCurrentIndex);

    ui->Portcombo->addItem(0,"默认");
    ui->Baudratecombo->insertItem(0, "默认");
    for (const QSerialPortInfo &info : QSerialPortInfo::availablePorts()) {

        ui->Portcombo->addItem(info.portName());
    }
    ui->Baudratecombo->addItems({"9600", "19200", "38400", "57600", "115200"});
    m_transport = new DeviceTransport(this); //modbus客户端发信息类
    initconfig();//初始化json
    m_datarepository = new DataRepository(this); // 数据库操作类
    m_alarmengine = new AlarmEngine(this);
    //ui创建设计
    m_status = new QLabel(this);
    m_status->setPixmap(QPixmap(":/disconnected").scaled(20,20));
    ui->statusbar->addWidget(new QLabel("连接状态:"));
    ui->statusbar->addWidget(m_status);
    ui->CustomPlot->addGraph();
    ui->CustomPlot->graph(0)->setPen(QPen(Qt::red));
    ui->CustomPlot->xAxis->setRange(0, 120); // X轴显示60秒
    ui->CustomPlot->yAxis->setRange(0, 1000); // 假设温度是0-500
    //ui->CustomPlot->graph(0)->rescaleValueAxis(true);//自动调节大小
    ui->CustomPlot->xAxis->setLabel("时间点");
    ui->CustomPlot->yAxis->setLabel("温度");
    //ui->CustomPlot->xAxis->setGrid(true);
    //ui->CustomPlot->yAxis->setGrid(true);
    ui->plotHistory->addGraph();
    ui->plotHistory->graph(0)->setPen(QPen(Qt::blue,2));
    QSharedPointer<QCPAxisTickerDateTime> dateTicker(new QCPAxisTickerDateTime);
    ui->plotHistory->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom);
    ui->plotHistory->axisRect()->setRangeDrag(Qt::Horizontal | Qt::Vertical);
    ui->plotHistory->axisRect()->setRangeZoom(Qt::Horizontal | Qt::Vertical);
    dateTicker->setDateTimeFormat("MM-dd HH:mm:ss");
    ui->plotHistory->xAxis->setTicker(dateTicker);
    ui->plotHistory->xAxis->setLabel("时间");
    ui->plotHistory->yAxis->setLabel("寄存器值");
    QSharedPointer<QCPAxisTickerDateTime> dateTicker1(new QCPAxisTickerDateTime);
    dateTicker1->setDateTimeFormat("MM-dd hh:mm:ss");
    dateTicker1->setDateTimeSpec(Qt::LocalTime);   // ← 必须显式指定
    dateTicker1->setTickCount(6);
    ui->plotHistory->xAxis->setTicker(dateTicker);
    m_timer = new QTimer(this);
    QStringList header = {"寄存器","寄存器值"};
    ui->tableWidget->setHorizontalHeaderLabels(header);
    ui->tableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->exportcsv->setEnabled(false);
    alarm = new QLabel(ui->widget_up);
    alarm->setText("⚠ 报警：当前值 ≥ 400");
    alarm->setAlignment(Qt::AlignCenter);
    alarm->setStyleSheet(
        "QLabel {"
        "  background-color: rgba(255, 59, 48, 220);"  // 半透明红
        "  color: white;"
        "  font-size: 16px;"
        "  font-weight: bold;"
        "  border-radius: 6px;"
        "}"
    );
    alarm->setGeometry(100,10,300,40);
    alarm->raise();
    alarm->hide();

    //信号槽连接
    connect(m_timer,&QTimer::timeout,m_transport,&DeviceTransport::readHoldingRegisters);
    connect(m_transport,&DeviceTransport::success_connected,this,[=](){
        m_timer->start(500);
        m_status->setPixmap(QPixmap(":/connected").scaled(20,20));   
    });
    connect(m_transport,&DeviceTransport::fail_disconnected,this,[=](){
        m_status->setPixmap(QPixmap(":/disconnected").scaled(20,20));
        m_timer->stop();
    });
    connect(this,&MainWindow::sendconnect,m_transport,&DeviceTransport::startconnect);
    connect(this,&MainWindow::send_task_param,m_transport,&DeviceTransport::setTaskParam);
    connect(this,&MainWindow::senddate,m_datarepository,&DataRepository::Select_History);
    connect(m_datarepository,&DataRepository::send_history_list,this,&MainWindow::drawhistory);
    connect(m_transport,&DeviceTransport::sendreply,this,&MainWindow::onReadFinished);
    connect(m_transport,&DeviceTransport::sendreply,m_datarepository,&DataRepository::DataInsert);
    connect(this,&MainWindow::sendexport,m_datarepository,&DataRepository::export_tabel);
    connect(m_datarepository,&DataRepository::fail_open,this,[=](){
        QMessageBox::critical(this,"警告","文件无法打开");
    });
    connect(m_datarepository,&DataRepository::success_export,this,[=](QString filepath){
        QMessageBox::information(this, "成功", "数据已导出到:\n" + filepath);
    });
    connect(this,&MainWindow::send_iswarn_data,m_alarmengine,&AlarmEngine::iswarn);
    connect(m_alarmengine,&AlarmEngine::send_safe,this,[=](){
        ui->tableWidget->item(0,0)->setBackgroundColor(QColor("#19232D"));
        ui->tableWidget->item(0,1)->setBackgroundColor(QColor("#19232D"));
        alarm->hide();
    });
    connect(m_alarmengine,&AlarmEngine::send_warn,this,[=](){
        ui->tableWidget->item(0,0)->setBackgroundColor(Qt::red);
        ui->tableWidget->item(0,1)->setBackgroundColor(Qt::red);
        alarm->show();
    });

}

MainWindow::~MainWindow()
{
    if(m_timer)
    {
        m_timer->stop();
    }
    delete ui;
}

void MainWindow::onReadFinished(int addr,QList<int> unit)
{
    int total = unit.count();
    if(unit.isEmpty()) return;
    int firstRegvalue = unit.value(0); // 提前拿第一个寄存器

    // 绘图
    int maxcount = 30;
    if(ui->CustomPlot->graph(0)->dataCount() >= maxcount){
        ui->CustomPlot->graph(0)->data()->removeBefore(ui->CustomPlot->graph(0)->data()->at(1)->key);
    }
    ui->CustomPlot->graph(0)->addData(m_xpoint, firstRegvalue);
    ui->CustomPlot->xAxis->setRange(m_xpoint - 29, m_xpoint);
    ui->CustomPlot->replot();
    m_xpoint ++;
    ui->CustomPlot->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom);
    ui->CustomPlot->axisRect()->setRangeDrag(Qt::Horizontal | Qt::Vertical);
    ui->CustomPlot->axisRect()->setRangeZoom(Qt::Horizontal | Qt::Vertical);
    ui->tableWidget->setRowCount(total);
    for(int i = 0; i < total; i++){
        int reg_index = addr + i;
        int reg_value = unit.value(i);
        if(ui->tableWidget->item(i,0) == nullptr) ui->tableWidget->setItem(i,0,new QTableWidgetItem(QString::number(reg_index)));
        if(ui->tableWidget->item(i,1) == nullptr) ui->tableWidget->setItem(i,1,new QTableWidgetItem(QString::number(reg_value)));
        ui->tableWidget->item(i,0)->setText(QString::number(reg_index));
        ui->tableWidget->item(i,1)->setText(QString::number(reg_value));
    }
    emit send_iswarn_data(firstRegvalue);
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

    emit senddate(starttime,endtime,index);
}

void MainWindow::on_exportcsv_clicked()
{

    QString filepath = QFileDialog::getSaveFileName(this,"保存位置","D:\\2026code\\Demo\\ModbusTcpDemo\\数据存放\\新建文本.csv","csv 文件(*.csv)");
    if(filepath.isEmpty()) return;
    QDateTime starttime = ui->dateTimeStart->dateTime();
    QDateTime endtime = ui->dateTimeEnd->dateTime();
    int index = ui->spinRegIndex->value();    
    emit sendexport(starttime,endtime,index,filepath);
}

void MainWindow::on_SetMonitor_clicked()
{
    if (m_timer->isActive()) {
        m_timer->stop();
        qDebug() << "【主界面】检测到点击，强制停止旧的定时器";
}
    if (m_connconfigs.isEmpty() || m_tasklist.isEmpty()) {
       QMessageBox::warning(this, "提示", "没有可用的连接或任务配置");
       return;
    }
    int connIndex = ui->choose_connect->currentIndex();
    if(connIndex < 0 || connIndex > m_connconfigs.size()) {
        QMessageBox::warning(this, "提示", "连接索引无效");
        return;
    }
    ConnectionConfig c = m_connconfigs.at(connIndex);
    if (connIndex == 0) {  // TCP
        if (!ui->SetIP->text().trimmed().isEmpty())
            c.ip = ui->SetIP->text().trimmed();
        if (!ui->SetPort->text().trimmed().isEmpty())
            c.port = ui->SetPort->text().toInt();
    } else {  // RTU (index 1)
        if (ui->Portcombo->currentIndex() != 0)
            c.portName = ui->Portcombo->currentText();
        if (ui->Baudratecombo->currentIndex() != 0)
            c.baudRate = ui->Baudratecombo->currentText().toInt();
    }

        // ---- 找任务 ----
    int taskIdx = -1;
    for (int i = 0; i < m_tasklist.size(); ++i) {
        if (m_tasklist.at(i).connectionId == c.id) { taskIdx = i; break; }
    }
    if (taskIdx < 0) {
        QMessageBox::warning(this, "提示", QString("连接 [%1] 下没有任务").arg(c.id));
        return;
    }
    emit sendconnect(c);
    emit send_task_param(m_tasklist.at(taskIdx));   
}
