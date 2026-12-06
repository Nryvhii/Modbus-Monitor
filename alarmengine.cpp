#include "alarmengine.h"

AlarmEngine::AlarmEngine(QObject *parent) : QObject(parent)
{

}

void AlarmEngine::iswarn(int value)
{
    if(value >= 400) emit send_warn();
    if(value < 400)  emit send_safe();
}
