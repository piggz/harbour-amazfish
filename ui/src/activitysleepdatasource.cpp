#include "activitysleepdatasource.h"

#include <QSqlQuery>

static const long MIN_SESSION_LENGTH = 5 * 60;
static const long MAX_WAKE_PHASE_LENGTH = 2 * 60 * 60;
static const int TYPE_LIGHT_SLEEP = 9;
static const int TYPE_DEEP_SLEEP = 11;
static const int TYPE_NO_CHANGE = 0;
static const int TYPE_IGNORE = 10;

int kind(int k)
{
    static int lastRealKind;
    k = k & 0xf; //just look at top 4 bits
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

Database::SleepSessionRecord ActivitySleepDataSource::calculateSleep(const QDate &day)
{
    qDebug() << "Calculating sleep for " << day;
    QDateTime startDate = QDateTime(day, QTime(12, 00)); //In localtime
    QDateTime endDate = startDate.addDays(1);
    Database::SleepSessionRecord session;
    QList<Database::SleepStage> stages;

    long previousSample = 0;
    QDateTime sleepSessionStart;
    QTime sleepStart;
    QTime sleepEnd;
    long lightSleepDuration = 0;
    long deepSleepDuration = 0;
    long durationSinceLastSleep = 0;
    int lastType = -1;
    Database::SleepStage currentStage;

    currentStage.type = -1;

    QString qry = "SELECT timestamp, raw_kind, raw_intensity FROM mi_band_activity WHERE timestamp >= " +
        QString::number(startDate.toMSecsSinceEpoch() / 1000) + " AND timestamp <= '" +
        QString::number(endDate.toMSecsSinceEpoch() / 1000) +   "' ORDER BY timestamp ASC";

    qDebug() << qry;

    QSqlQuery query;
    if (query.exec(qry)) {
        while (query.next()) {
            qint64 d = query.value(0).toLongLong();
            int k = kind(query.value(1).toInt());

            if (isSleep(k)) {
                if (!sleepSessionStart.isValid()) {
                    session.sleepSessionStart = QDateTime::fromMSecsSinceEpoch(d * 1000);
                    currentStage.type = k;
                    currentStage.stageStart = QTime::fromMSecsSinceStartOfDay(d * 1000);
                    qDebug() << "Setting sleep start to " << d << sleepStart;
                }

                sleepEnd = QTime::fromMSecsSinceStartOfDay(d * 1000);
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
                    if (sleepStart.isValid() && durationSinceLastSleep > MAX_WAKE_PHASE_LENGTH) { //Sleep is over
                        if (lightSleepDuration + deepSleepDuration > MIN_SESSION_LENGTH) {
                            session.sleepStart = sleepStart;
                            session.sleepEnd = sleepEnd;
                            session.lightSleepDuration = lightSleepDuration;
                            session.deepSleepDuration = deepSleepDuration;
                            session.remSleepDuration = 0;
                            session.awakeDuration = 0;
                            // qDebug() << "Sleep Session" << ss.sleepStart << ss.sleepEnd << ss.lightSleepDuration << ss.deepSleepDuration;

                        }
                        sleepStart = QTime();
                        sleepEnd = QTime();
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
            query.next();
        }
    } else {
        qDebug() << "Error executing query";
    }

    return session;
}

bool ActivitySleepDataSource::isSleep(int kind)
{
    int k = (int)kind & 0xf;
    return k == TYPE_DEEP_SLEEP || k == TYPE_LIGHT_SLEEP;
}