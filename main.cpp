#include "mainwindow.h"
#include "ConfigStructs.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    QFile f(":qdarkstyle/dark/darkstyle.qss");
    if (!f.open(QFile::ReadOnly | QFile::Text)) {
        qWarning() << "无法加载样式表文件";
    } else {
        QTextStream ts(&f);
        a.setStyleSheet(ts.readAll());
        f.close();
    }
    qRegisterMetaType<ConnectionConfig>("ConnectionConfig");
    qRegisterMetaType<TaskConfig>("TaskConfig");
    MainWindow w;
    w.show();
    return a.exec();
}
