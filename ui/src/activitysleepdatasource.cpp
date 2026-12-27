#include "activitysleepdatasource.h"

#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>

#include <amazfishconfig.h>

static const long MIN_SESSION_LENGTH = 5 * 60;
static const long MAX_WAKE_PHASE_LENGTH = 2 * 60 * 60;
static const int TYPE_LIGHT_SLEEP = 9;
static const int TYPE_DEEP_SLEEP = 11;
static const int TYPE_NO_CHANGE = 0;
static const int TYPE_IGNORE = 10;

static int kind(int k, int& lastRealKind)
{
    k = k & 0xf; // just look at top 4 bits
    if (k == TYPE_IGNORE || k == TYPE_NO_CHANGE) {
        return lastRealKind;
    }
    lastRealKind = k;
    return k;
}

ActivitySleepDataSource::ActivitySleepDataSource()
{
    qDebug() << Q_FUNC_INFO;
}

Database::SleepSessionRecord ActivitySleepDataSource::calculateSleep(const QDate& day)
{
    qDebug() << "Calculating sleep for " << day;
    const QTime dayBoundary(AmazfishConfig::instance()->appSleepDayBoundary(), 0);
    QDateTime startDate = QDateTime(day, dayBoundary); // In localtime
    QDateTime endDate = startDate.addDays(1);
    Database::SleepSessionRecord session;

    long previousSample = 0;
    QDateTime sleepStart;
    QDateTime sleepEnd;
    long lightSleepDuration = 0;
    long deepSleepDuration = 0;
    long durationSinceLastSleep = 0;
    int lastRealKind = 0;
    int lastType = -1;
    Database::SleepStage currentStage;

    currentStage.type = -1;

    QSqlQuery query;
    query.prepare("SELECT timestamp, raw_kind FROM mi_band_activity WHERE timestamp >= ? AND timestamp < ? ORDER BY timestamp ASC");
    query.addBindValue(startDate.toMSecsSinceEpoch() / 1000);
    query.addBindValue(endDate.toMSecsSinceEpoch() / 1000);

    if (query.exec()) {
        while (query.next()) {
            qint64 d = query.value(0).toLongLong();
            int k = kind(query.value(1).toInt(), lastRealKind);

            if (isSleep(k)) {
                if (!sleepStart.isValid()) {
                    sleepStart = QDateTime::fromMSecsSinceEpoch(d * 1000);
                    if (!session.sleepSessionStart.isValid()) {
                        session.sleepSessionStart = sleepStart;
                    }
                    currentStage.type = k;
                    currentStage.stageStart = QTime::fromMSecsSinceStartOfDay(d * 1000);
                    qDebug() << "Setting sleep start to " << d << sleepStart;
                }

                sleepEnd = QDateTime::fromMSecsSinceEpoch(d * 1000);
                durationSinceLastSleep = 0;
            }

            if (previousSample != 0) {
                long durationSinceLastSample = d - previousSample;
                if (k == TYPE_LIGHT_SLEEP) {
                    lightSleepDuration += durationSinceLastSample;
                } else if (k == TYPE_DEEP_SLEEP) {
                    deepSleepDuration += durationSinceLastSample;
                } else {
                    durationSinceLastSleep += durationSinceLastSample;
                    if (sleepStart.isValid() && durationSinceLastSleep > MAX_WAKE_PHASE_LENGTH) { // Sleep is over
                        addSleep(session, sleepStart, sleepEnd, lightSleepDuration, deepSleepDuration);
                        sleepStart = QDateTime();
                        sleepEnd = QDateTime();
                        lightSleepDuration = 0;
                        deepSleepDuration = 0;
                    }
                }

                if (k != lastType) {
                    if (currentStage.type != -1) {
                        currentStage.stageEnd = QTime::fromMSecsSinceStartOfDay(previousSample * 1000);

                        session.stages.push_back(currentStage);
                        currentStage.type = k;
                        currentStage.stageStart = QTime::fromMSecsSinceStartOfDay(d * 1000);
                    }
                    lastType = k;
                }
            }
            previousSample = d;
        }
        addSleep(session, sleepStart, sleepEnd, lightSleepDuration, deepSleepDuration);
        // The record holds minutes, like the Zepp OS sessions
        session.lightSleepDuration /= 60;
        session.deepSleepDuration /= 60;
    } else {
        qWarning() << "Error executing query" << query.lastError().text();
    }

    return session;
}

// Adds one sleep period to the night.
void ActivitySleepDataSource::addSleep(Database::SleepSessionRecord& session, const QDateTime& sleepStart,
    const QDateTime& sleepEnd, long lightSleepDuration, long deepSleepDuration)
{
    if (lightSleepDuration + deepSleepDuration <= MIN_SESSION_LENGTH) {
        return;
    }
    if (!session.sleepStart.isValid()) {
        session.sleepStart = sleepStart.time();
    }
    session.sleepEnd = sleepEnd.time();
    session.lightSleepDuration += lightSleepDuration;
    session.deepSleepDuration += deepSleepDuration;
}

bool ActivitySleepDataSource::isSleep(int kind)
{
    int k = (int)kind & 0xf;
    return k == TYPE_DEEP_SLEEP || k == TYPE_LIGHT_SLEEP;
}