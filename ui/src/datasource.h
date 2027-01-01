#ifndef DATASOURCE_H
#define DATASOURCE_H

#include <QDateTime>
#include <QObject>
#include <QVariant>

#include <database.h>

class DataSource: public QObject
{
    Q_OBJECT

public:
    enum Type {
        Heartrate = 1,
        Steps = 2,
        Sleep = 3,
        Intensity = 4,
        StepSummary = 5,
        SleepSummary = 6,
        BatteryLog = 7,
        HRV = 8,
        Spo2Normal = 9,
        Spo2Sleep = 10,
        BodyTemperature = 11,
        StressAuto = 12,
        StressManual = 13,
        StressSummary = 14,
        SleepPhases = 15 // the night that ends on the morning of the day: x, y = 1 deep, 2 light, 3 REM, 4 awake
    };
    Q_ENUM(Type)

    DataSource();

    Q_INVOKABLE QVariant data(const DataSource::Type type, const QDate  &day);

private:
    virtual Database::SleepSessionRecord calculateSleep(const QDate& day);
    bool isSleep(int kind);
    QList<QVariant> sleepPhases(const QDate& day);
};

#endif // DATASOURCE_H
