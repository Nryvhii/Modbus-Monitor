#ifndef ALARMENGINE_H
#define ALARMENGINE_H

#include <QObject>

class AlarmEngine : public QObject
{
    Q_OBJECT
public:
    explicit AlarmEngine(QObject *parent = nullptr);
    void iswarn(double value,double alarm_limit);

signals:
    void send_warn();
    void send_safe();
};

#endif // ALARMENGINE_H
