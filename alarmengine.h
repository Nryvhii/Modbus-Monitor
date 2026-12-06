#ifndef ALARMENGINE_H
#define ALARMENGINE_H

#include <QObject>

class AlarmEngine : public QObject
{
    Q_OBJECT
public:
    explicit AlarmEngine(QObject *parent = nullptr);
    void iswarn(int value);

signals:
    void send_warn();
    void send_safe();
};

#endif // ALARMENGINE_H
