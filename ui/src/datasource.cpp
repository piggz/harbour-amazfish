#include "datasource.h"
#include "activitykind.h"
#include "amazfish.h"

#include <amazfishconfig.h>

#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QTimeZone>
#include <QVariant>

static const long MIN_SESSION_LENGTH = 5 * 60;
static const long MAX_WAKE_PHASE_LENGTH = 2 * 60 * 60;
static const int TYPE_LIGHT_SLEEP = 9;
static const int TYPE_DEEP_SLEEP = 11;
static const int TYPE_NO_CHANGE = 0;
static const int TYPE_IGNORE = 10;

DataSource::DataSource()
{
}

QVariant DataSource::data(const Type type, const QDate &day)
{
    QList<QVariant> result;

    QString qry;

    QDateTime sd;
    sd.setDate(day);
    sd.setTime(QTime(0,0));
    sd.setTimeZone(QTimeZone::systemTimeZone());

    if (type == DataSource::SleepPhases) {
        return sleepPhases(day);
    }

    if (type == DataSource::SleepSummary) {
        for (int i = 0; i < 10; i++) {
            Database::SleepSessionRecord session = calculateSleep(day.addDays(-10 + i));
            QVariantMap pt;
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
            pt["x"] = day.addDays(-10 + i).startOfDay().toMSecsSinceEpoch() / 1000;
#else
            pt["x"] = QDateTime(day.addDays(-10 + i)).toMSecsSinceEpoch() / 1000;
#endif

            pt["y"] = session.lightSleepDuration / 60.0f;
            pt["z"] = session.deepSleepDuration / 60.0f;
            pt["a"] = session.remSleepDuration / 60.0f;
            pt["b"] = session.awakeDuration / 60.0f;

            pt["hr"] = session.avgHr;
            pt["score"] = session.score;

            result.append(pt);
        }
        // qDebug() << "Sleep data:" << result;

    } else {
        if (type == DataSource::Heartrate) {
            qry = "SELECT timestamp_dt, heartrate, timestamp FROM mi_band_activity WHERE heartrate < 255 AND timestamp >= '" +
                    QString::number(sd.toMSecsSinceEpoch() / 1000) +  "' AND timestamp <= '" +
                    QString::number((sd.toMSecsSinceEpoch() / 1000) + 86400)  + "' ORDER BY timestamp ASC";
        } else if (type == DataSource::Steps) {
            qry = "SELECT timestamp_dt, steps, timestamp FROM mi_band_activity WHERE timestamp >= '" +
                    QString::number(sd.toMSecsSinceEpoch() / 1000) +  "' AND timestamp <= '" +
                    QString::number((sd.toMSecsSinceEpoch() / 1000) + 86400) +  "' ORDER BY timestamp ASC";
        } else if (type == DataSource::Intensity) {
            qry = "SELECT timestamp_dt, ((raw_intensity / 255.0) * 100), timestamp FROM mi_band_activity WHERE timestamp >= '" +
                    QString::number(sd.toMSecsSinceEpoch() / 1000) +  "' AND timestamp <= '" +
                    QString::number((sd.toMSecsSinceEpoch() / 1000) + 86400) +  "' ORDER BY timestamp ASC";
        } else if (type == DataSource::StepSummary) {
            qry = "SELECT date(timestamp_dt), sum(steps) FROM mi_band_activity WHERE date(timestamp_dt) >= date('" +
                    day.toString("yyyy-MM-ddT00:00:00") + "','-10 day') AND timestamp_dt <= '" +
                    day.toString("yyyy-MM-ddT23:59:59") +  "' GROUP BY date(timestamp_dt) ORDER BY timestamp_dt ASC";
        } else if (type == DataSource::BatteryLog) {
            // average per hour: the hour is the text "yyyy-MM-ddTHH" of the stored local time
            qry = "SELECT substr(timestamp_dt, 1, 13) || ':00:00', avg(value) FROM info_log "
                  "WHERE timestamp_dt >= date('"
                + day.toString("yyyy-MM-ddT00:00:00") + "','-10 day') AND timestamp_dt <= '"
                + day.toString("yyyy-MM-ddT23:59:59") + "' AND key = '"
                + QString::number((int)Amazfish::Info::INFO_BATTERY)
                + "' GROUP BY substr(timestamp_dt, 1, 13) ORDER BY 1 ASC"; // 7 = AbstractDevice::INFO_BATTERY
        } else if (type == DataSource::HRV) {
            qry = "SELECT hrv_timestamp_dt, hrv_value FROM hrv WHERE hrv_timestamp_dt >= '" +
                    day.toString("yyyy-MM-ddT00:00:00") + "' AND hrv_timestamp_dt <= '" +
                    day.toString("yyyy-MM-ddT23:59:59") +  "' ORDER BY hrv_timestamp_dt ASC";
        } else if (type == DataSource::Spo2Normal) {
            qry = "SELECT spo2_timestamp_dt, spo2_value FROM spo2 WHERE date(spo2_timestamp_dt) >= date('" +
                    day.toString("yyyy-MM-ddT00:00:00") + "','-10 day') AND spo2_timestamp_dt <= '" +
                    day.toString("yyyy-MM-ddT23:59:59") +  "' GROUP BY date(spo2_timestamp_dt) ORDER BY spo2_timestamp_dt ASC";
        } else if (type == DataSource::Spo2Sleep) {
            qry = "SELECT spo2sleep_timestamp_dt, spo2sleep_value FROM spo2sleep WHERE date(spo2sleep_timestamp_dt) >= date('" +
                    day.toString("yyyy-MM-ddT00:00:00") + "','-10 day') AND spo2sleep_timestamp_dt <= '" +
                    day.toString("yyyy-MM-ddT23:59:59") +  "' GROUP BY date(spo2sleep_timestamp_dt) ORDER BY spo2sleep_timestamp_dt ASC";
        } else if (type == DataSource::BodyTemperature) {
            qry = "SELECT temperature_timestamp_dt, temperature_value FROM temperature WHERE temperature_timestamp_dt >= '" +
                    day.toString("yyyy-MM-ddT00:00:00") + "' AND temperature_timestamp_dt <= '" +
                    day.toString("yyyy-MM-ddT23:59:59") +  "' AND temperature_type = 'skin' AND temperature_location = 'wrist'" +
                    " ORDER BY temperature_timestamp_dt ASC";
        } else if (type == DataSource::StressAuto) {
            qry = "SELECT stress_timestamp_dt, stress_value FROM stress WHERE stress_type = 1 AND stress_timestamp_dt >= '" +
                    day.toString("yyyy-MM-ddT00:00:00") + "' AND stress_timestamp_dt <= '" +
                    day.toString("yyyy-MM-ddT23:59:59") +  "' AND stress_type = 1" +
                    " ORDER BY stress_timestamp_dt ASC";
        } else if (type == DataSource::StressSummary) {
            qry = "SELECT date(stress_timestamp_dt), sum(stress_value) / count(stress_value) FROM stress WHERE date(stress_timestamp_dt) >= date('" +
                    day.toString("yyyy-MM-ddT00:00:00") + "','-10 day') AND stress_timestamp_dt <= '" +
                    day.toString("yyyy-MM-ddT23:59:59") +  "' GROUP BY date(stress_timestamp_dt) ORDER BY date(stress_timestamp_dt) ASC";
        } else if (type == DataSource::StressManual) { //Latest Manual reading
            qry = "SELECT stress_timestamp_dt, stress_value FROM stress WHERE stress_type = 2"
                    " ORDER BY stress_timestamp_dt DESC LIMIT 1";
        }

        qDebug() << qry;
        QSqlQuery query;
        if (query.exec(qry)) {
            while (query.next()) {
                QVariant d = query.value(0);
                QVariant h = query.value(1);

                QVariantMap pt;
                pt["x"] = d.toDateTime().toMSecsSinceEpoch() / 1000;
                pt["y"] = h.toDouble();
                result.append(pt);
            }
        } else {
            qWarning() << "Error executing query" << query.lastError().text();
        }
    }
    return result;
}

Database::SleepSessionRecord DataSource::calculateSleep(const QDate& day)
{
    Database::SleepSessionRecord session;
    QDateTime startDate = QDateTime(day, QTime(00, 00)); // In localtime

    QString qry = "SELECT sleep_id, sleep_midnight_timestamp, sleep_session_timestamp, sleep_start, sleep_end, avg_hr, score, light_sleep_duration, deep_sleep_duration, rem_sleep_duration, awake_duration, stage_start, stage_end, stage_type "
                  "FROM sleep_session LEFT JOIN sleep_stage on sleep_session.sleep_id = sleep_stage.sleep_session_id WHERE sleep_midnight_timestamp = "
        + QString::number(startDate.toMSecsSinceEpoch() / 1000);

    bool first = true;

    QSqlQuery query;
    if (query.exec(qry)) {
        while (query.next()) {
            if (first) {
                session.timestampMidnight = QDateTime::fromMSecsSinceEpoch(query.value(1).toLongLong() * 1000);
                session.sleepSessionStart = QDateTime::fromMSecsSinceEpoch(query.value(2).toLongLong() * 1000);
                session.sleepStart = QTime::fromMSecsSinceStartOfDay(query.value(3).toInt() * 1000);
                session.sleepEnd = QTime::fromMSecsSinceStartOfDay(query.value(4).toInt() * 1000);
                session.avgHr = query.value(5).toInt();
                session.score = query.value(6).toInt();
                session.lightSleepDuration = query.value(7).toInt();
                session.deepSleepDuration = query.value(8).toInt();
                session.remSleepDuration = query.value(9).toInt();
                session.awakeDuration = query.value(10).toInt();
                first = false;
            }
            if (query.isNull(13)) { // session without stages
                continue;
            }
            Database::SleepStage stg;
            stg.stageStart = QTime::fromMSecsSinceStartOfDay(query.value(11).toInt() * 1000);
            stg.stageEnd = QTime::fromMSecsSinceStartOfDay(query.value(12).toInt() * 1000);
            stg.type = query.value(13).toInt();
            session.stages << stg;
        }
    } else {
        qWarning() << "Error executing query" << query.lastError().text();
    }
    qDebug() << session;

    return session;
}

// One point for 5 minutes, from the first to the last minute of sleep: a bar a minute is thinner than a pixel.
// The first point has the start of the first minute ("start"), the last one the last minute ("end").
// The point has the most awake phase of its minutes, so that a short wake-up stays visible.
QList<QVariant> DataSource::sleepPhases(const QDate& day)
{
    const QDate evening = day.addDays(-1);
    QList<QPair<qint64, int>> minutes; // time, phase

    // Watches with sleep sessions report the phases as stages, with the time of day only
    const Database::SleepSessionRecord session = calculateSleep(evening);
    for (const Database::SleepStage& stage : session.stages) {
        int phase = 4;
        if (stage.type == ActivityKind::DeepSleep) {
            phase = 1;
        } else if (stage.type == ActivityKind::LightSleep) {
            phase = 2;
        } else if (stage.type == ActivityKind::REMSleep) {
            phase = 3;
        }
        const QDateTime start(stage.stageStart >= QTime(12, 0) ? evening : day, stage.stageStart);
        const QDateTime end(stage.stageEnd >= QTime(12, 0) ? evening : day, stage.stageEnd);
        for (QDateTime minute = start; minute < end; minute = minute.addSecs(60)) {
            minutes.append(qMakePair(minute.toMSecsSinceEpoch() / 1000, phase));
        }
    }

    // Other watches: the sleep kinds of the activity, from noon to noon
    if (minutes.isEmpty()) {
        const QDateTime noon(evening, QTime(12, 0));
        QSqlQuery query;
        query.prepare("SELECT timestamp, raw_kind FROM mi_band_activity WHERE timestamp >= ? AND timestamp < ? "
                      "ORDER BY timestamp ASC");
        query.addBindValue(noon.toMSecsSinceEpoch() / 1000);
        query.addBindValue(noon.addDays(1).toMSecsSinceEpoch() / 1000);
        if (!query.exec()) {
            qWarning() << "Error executing query" << query.lastError().text();
        }
        int lastKind = 0;
        int sleepEnd = 0;
        while (query.next()) {
            int kind = query.value(1).toInt() & 0xf;
            if (kind == TYPE_NO_CHANGE || kind == TYPE_IGNORE) {
                kind = lastKind;
            }
            lastKind = kind;
            const bool asleep = kind == TYPE_DEEP_SLEEP || kind == TYPE_LIGHT_SLEEP;
            if (!asleep && minutes.isEmpty()) {
                continue;
            }
            minutes.append(qMakePair(query.value(0).toLongLong(),
                kind == TYPE_DEEP_SLEEP ? 1 : (kind == TYPE_LIGHT_SLEEP ? 2 : 4)));
            if (asleep) {
                sleepEnd = minutes.size();
            }
        }
        // awake after the last minute of sleep
        minutes = minutes.mid(0, sleepEnd);
    }

    QList<QVariant> result;
    for (int i = 0; i < minutes.size(); i++) {
        const qint64 slot = minutes.at(i).first / 300 * 300;
        QVariantMap last = result.isEmpty() ? QVariantMap() : result.last().toMap();
        if (!result.isEmpty() && last["x"].toLongLong() == slot) {
            if (minutes.at(i).second > last["y"].toInt()) {
                last["y"] = minutes.at(i).second;
                result.last() = last;
            }
            continue;
        }
        QVariantMap pt;
        pt["x"] = slot;
        pt["y"] = minutes.at(i).second;
        result.append(pt);
    }
    // the exact start and end of the night, which the 5 minute points round
    if (!result.isEmpty()) {
        QVariantMap first = result.first().toMap();
        first["start"] = minutes.first().first;
        result.first() = first;
        QVariantMap last = result.last().toMap();
        last["end"] = minutes.last().first;
        result.last() = last;
    }
    return result;
}
