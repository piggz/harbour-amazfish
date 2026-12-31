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
        // the day in 5 minutes: x, k = 0 inactive, 1 active, 2 light sleep, 3 deep sleep, i = intensity in %
        Activity = 16,
        StepSummary = 5,
        SleepSummary = 6,
        BatteryLog = 7,
        HRV = 8,
        Spo2Normal = 9,
        Spo2Sleep = 10,
        BodyTemperature = 11,
        StressAuto = 12,
        StressManual = 13,
        StressSummary = 14
    };
    Q_ENUM(Type)

    DataSource();

    Q_INVOKABLE QVariant data(const DataSource::Type type, const QDate  &day);
    QList<QVariant> activity(const QDate& day);

private:
    virtual Database::SleepSessionRecord calculateSleep(const QDate& day);
    bool isSleep(int kind);
};

#endif // DATASOURCE_H
