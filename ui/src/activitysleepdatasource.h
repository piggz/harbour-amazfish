#ifndef ACTIVITYSLEEPDATASOURCE_H
#define ACTIVITYSLEEPDATASOURCE_H

#include "datasource.h"

class ActivitySleepDataSource : public DataSource
{
public:
    ActivitySleepDataSource();

protected:
    Database::SleepSessionRecord calculateSleep(const QDate &day) override;

private:
    bool isSleep(int kind);
};

#endif // ACTIVITYSLEEPDATASOURCE_H
