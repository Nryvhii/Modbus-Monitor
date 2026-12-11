#include "alarmengine.h"

AlarmEngine::AlarmEngine(QObject *parent) : QObject(parent)
{

}

void AlarmEngine::iswarn(double value,double alarm_limit)
{
    if(value >= alarm_limit) emit send_warn();
    if(value < alarm_limit)  emit send_safe();
}
