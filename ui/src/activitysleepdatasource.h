#ifndef ACTIVITYSLEEPDATASOURCE_H
#define ACTIVITYSLEEPDATASOURCE_H

#include "datasource.h"

class ActivitySleepDataSource : public DataSource {
public:
    ActivitySleepDataSource();

protected:
    Database::SleepSessionRecord calculateSleep(const QDate& day) override;

private:
    bool isSleep(int kind);
    void addSleep(Database::SleepSessionRecord& session, const QDateTime& sleepStart, const QDateTime& sleepEnd,
        long lightSleepDuration, long deepSleepDuration);
};

#endif // ACTIVITYSLEEPDATASOURCE_H
