#include "dataproviderfactory.h"
#include "activitysleepdatasource.h"

#include <QDebug>
#include <functional>

using DataCreator = std::function<DataSource*()>;

static const QMap<QString, DataCreator> dataMap = {
    { "amazfitbip", []() { return new ActivitySleepDataSource(); } },
    { "amazfitbiplite", []() { return new ActivitySleepDataSource(); } },
    { "amazfitbips", []() { return new ActivitySleepDataSource(); } },
    { "amazfitgtr", []() { return new ActivitySleepDataSource(); } },
    { "amazfitgtr2", []() { return new ActivitySleepDataSource(); } },
    { "amazfitgts", []() { return new ActivitySleepDataSource(); } },
    { "amazfitgts2", []() { return new ActivitySleepDataSource(); } },
    { "amazfitneo", []() { return new ActivitySleepDataSource(); } },
    { "banglejs", []() { return new ActivitySleepDataSource(); } },
    { "demo", []() { return new ActivitySleepDataSource(); } },
    { "dk08", []() { return new ActivitySleepDataSource(); } },
};

DataSource* DataProviderFactory::dataSource(const QString& deviceType)
{
    qDebug() << Q_FUNC_INFO << ": requested data source of type:" << deviceType;

    if (dataMap.contains(deviceType)) {
        return dataMap.value(deviceType)();
    }

    qWarning() << "Returning default DataSource";
    return new DataSource();
}