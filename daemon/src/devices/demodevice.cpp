#include "demodevice.h"
#include "activitykind.h"
#include "amazfishconfig.h"
#include "database.h"

#include <QDebug>
#include <QMap>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QtMath>

// Sleep phases in mi_band_activity.raw_kind, as the UI reads them
static const int LIGHT_SLEEP = 9;
static const int DEEP_SLEEP = 11;

// Battery level at an hour of the demo week: charged to 100 % every 4 days at 21:00, then 0.7 % less an hour with a
// little noise, as a real watch reports it
static int battery(int hour)
{
    const int hoursSinceCharge = (hour + 75) % 96;
    return qBound(5, 100 - hoursSinceCharge * 7 / 10 + (hour * 7) % 5 - 2, 100);
}

// Distance in meters between two positions (haversine)
static double distanceMeters(double latitude1, double longitude1, double latitude2, double longitude2)
{
    const double dLatitude = qDegreesToRadians(latitude2 - latitude1);
    const double dLongitude = qDegreesToRadians(longitude2 - longitude1);
    const double cosines = qCos(qDegreesToRadians(latitude1)) * qCos(qDegreesToRadians(latitude2));
    const double a = qSin(dLatitude / 2) * qSin(dLatitude / 2) + cosines * qSin(dLongitude / 2) * qSin(dLongitude / 2);
    return 6371000 * 2 * qAtan2(qSqrt(a), qSqrt(1 - a));
}

// A GPX 1.1 track for the sports page, close to a recorded one: a point every 10 s on a loop around the center, a hill
// on the way out, slower uphill, a heart rate that rises in the first minutes and on the climb, and a few meters of
// GPS noise. The summary of the track goes to sports_meta, as a watch writes it.
struct DemoMeta {
    QString key;
    double value;
    QString unit;
};

struct DemoTrack {
    QString gpx;
    QList<DemoMeta> meta;
};

static DemoTrack demoTrack(const QDateTime& start, int minutes, double latitude, double longitude, double radius,
    double hillMeters, int workHeartRate, int kcalPerMinute)
{
    const int step = 10; // seconds between two points
    const int count = minutes * 60 / step;
    DemoTrack track;
    track.gpx = QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                               "<gpx version=\"1.1\" creator=\"Amazfish demo\" "
                               "xmlns:gpxtpx=\"http://www.garmin.com/xmlschemas/TrackPointExtension/v1\">"
                               "<trk><trkseg>\n");
    double distance = 0;
    double ascent = 0;
    double descent = 0;
    double minAltitude = 1e9;
    double maxAltitude = -1e9;
    int heartRateSum = 0;
    int maxHeartRate = 0;
    double lastLatitude = 0;
    double lastLongitude = 0;
    double lastAltitude = 0;
    for (int i = 0; i <= count; i++) {
        const double part = double(i) / count;
        // slower in the second quarter of the loop, where the hill is: the angle grows slower there
        const double angle = 2 * M_PI * (part + 0.04 * qSin(2 * M_PI * part));
        const double altitude = 200 + hillMeters * (1 - qCos(angle)) / 2 + 3 * qSin(7 * angle);
        // not a circle: the streets bend the loop
        const double bend = radius * (1 + 0.15 * qSin(3 * angle) + 0.08 * qSin(5 * angle + 1));
        // At 50 degrees north, one degree of longitude is about 1.5 times shorter than one degree of latitude.
        const double pointLatitude = latitude + bend * qSin(angle) + 0.00003 * qSin(i * 1.7);
        const double pointLongitude = longitude + bend * 1.5 * qCos(angle) + 0.00004 * qCos(i * 2.3);
        const double climb = i > 0 ? altitude - lastAltitude : 0;
        const double warmUp = 1 - qExp(-i * step / 120.0);
        const int heartRate = qRound(95 + (workHeartRate - 95) * warmUp + qMax(0.0, climb) * 4 + 3 * qSin(i * 0.9));
        if (i > 0) {
            distance += distanceMeters(lastLatitude, lastLongitude, pointLatitude, pointLongitude);
            ascent += qMax(0.0, climb);
            descent += qMax(0.0, -climb);
        }
        minAltitude = qMin(minAltitude, altitude);
        maxAltitude = qMax(maxAltitude, altitude);
        heartRateSum += heartRate;
        maxHeartRate = qMax(maxHeartRate, heartRate);
        lastLatitude = pointLatitude;
        lastLongitude = pointLongitude;
        lastAltitude = altitude;

        track.gpx += QStringLiteral("<trkpt lat=\"%1\" lon=\"%2\"><ele>%3</ele><time>%4</time><extensions>"
                                    "<gpxtpx:TrackPointExtension><gpxtpx:hr>%5</gpxtpx:hr></gpxtpx:TrackPointExtension>"
                                    "</extensions></trkpt>\n")
                         .arg(pointLatitude, 0, 'f', 6)
                         .arg(pointLongitude, 0, 'f', 6)
                         .arg(altitude, 0, 'f', 1)
                         .arg(start.addSecs(i * step).toUTC().toString(Qt::ISODate))
                         .arg(heartRate);
    }
    track.gpx += QStringLiteral("</trkseg></trk></gpx>\n");

    const int seconds = minutes * 60;
    track.meta = {
        { "activeSeconds", double(seconds), "seconds" },
        { "distanceMeters", double(qRound(distance)), "meters" },
        { "averageHR", double(qRound(double(heartRateSum) / (count + 1))), "bpm" },
        { "maxHR", double(maxHeartRate), "bpm" },
        { "ascentMeters", double(qRound(ascent)), "meters" },
        { "descentMeters", double(qRound(descent)), "meters" },
        { "minAltitude", double(qRound(minAltitude)), "meters" },
        { "maxAltitude", double(qRound(maxAltitude)), "meters" },
        { "averageKMPaceSeconds", double(qRound(seconds / (distance / 1000))), "seconds_km" },
        { "caloriesBurnt", double(minutes * kcalPerMinute), "calories" },
    };
    return track;
}

DemoDevice::DemoDevice(const QString& pairedName, QObject* parent)
    : AbstractDevice(pairedName, parent)
{
    // DeviceInterface opens the database before it creates the device.
    QSqlQuery query;
    if (query.exec("SELECT count(*) FROM mi_band_activity") && query.next() && query.value(0).toInt() == 0) {
        addSampleData();
    }
}

Amazfish::Features DemoDevice::supportedFeatures() const
{
    return Amazfish::Feature::FEATURE_HRM | Amazfish::Feature::FEATURE_WEATHER | Amazfish::Feature::FEATURE_ACTIVITY
        | Amazfish::Feature::FEATURE_STEPS | Amazfish::Feature::FEATURE_ALARMS | Amazfish::Feature::FEATURE_ALERT
        | Amazfish::Feature::FEATURE_EVENT_REMINDER | Amazfish::Feature::FEATURE_MUSIC_CONTROL
        | Amazfish::Feature::FEATURE_BUTTON_ACTION | Amazfish::Feature::FEATURE_SCREENSHOT
        | Amazfish::Feature::FEATURE_FILE_INSTALL | Amazfish::Feature::FEATURE_SPO2;
}

Amazfish::DataTypes DemoDevice::supportedDataTypes() const
{
    return Amazfish::DataType::TYPE_DEBUGLOG | Amazfish::DataType::TYPE_ACTIVITY | Amazfish::DataType::TYPE_GPS_TRACK
        | Amazfish::DataType::TYPE_STRESS | Amazfish::DataType::TYPE_SPO2 | Amazfish::DataType::TYPE_PAI
        | Amazfish::DataType::TYPE_HEART_RATE | Amazfish::DataType::TYPE_SLEEP_RESPIRATORY_RATE
        | Amazfish::DataType::TYPE_TEMPERATURE | Amazfish::DataType::TYPE_SLEEP
        | Amazfish::DataType::TYPE_HUAMI_STATISTICS | Amazfish::DataType::TYPE_HRV;
}

QString DemoDevice::deviceType() const
{
    return "demo";
}

AbstractFirmwareInfo* DemoDevice::firmwareInfo(const QByteArray& bytes, const QString& fileName)
{
    Q_UNUSED(bytes);
    Q_UNUSED(fileName);
    return nullptr;
}

void DemoDevice::sendAlert(const Amazfish::WatchNotification& notification)
{
    qDebug() << Q_FUNC_INFO << notification.summary;
}

void DemoDevice::incomingCall(const QString& caller)
{
    qDebug() << Q_FUNC_INFO << caller;
}

void DemoDevice::incomingCallEnded()
{
    qDebug() << Q_FUNC_INFO;
}

void DemoDevice::connectToDevice()
{
    // No Bluetooth: the watch is there at once.
    setConnectionState("authenticated");
}

void DemoDevice::disconnectFromDevice()
{
    setConnectionState("disconnected");
}

void DemoDevice::fetchData(Amazfish::DataTypes dataTypes)
{
    Q_UNUSED(dataTypes);
    emit message(tr("Demo device: nothing to download"));
}

void DemoDevice::refreshInformation()
{
    // The UI updates its values from these signals.
    const Amazfish::Info infos[] = { Amazfish::Info::INFO_SWVER, Amazfish::Info::INFO_HWVER, Amazfish::Info::INFO_SERIAL,
        Amazfish::Info::INFO_GPSVER, Amazfish::Info::INFO_BATTERY, Amazfish::Info::INFO_STEPS,
        Amazfish::Info::INFO_HEARTRATE, Amazfish::Info::INFO_MODEL, Amazfish::Info::INFO_FW_REVISION,
        Amazfish::Info::INFO_MANUFACTURER, Amazfish::Info::INFO_SPO2 };
    for (Amazfish::Info i : infos) {
        emit informationChanged(i, information(i));
    }
}

QString DemoDevice::information(Amazfish::Info i) const
{
    switch (i) {
    case Amazfish::Info::INFO_SWVER:
    case Amazfish::Info::INFO_FW_REVISION:
        return "1.0.0";
    case Amazfish::Info::INFO_HWVER:
    case Amazfish::Info::INFO_GPSVER:
        return "1.0";
    case Amazfish::Info::INFO_SERIAL:
        return "DEMO-0001";
    case Amazfish::Info::INFO_MODEL:
        return "Demo watch";
    case Amazfish::Info::INFO_MANUFACTURER:
        return "Amazfish";
    case Amazfish::Info::INFO_BATTERY:
        return "80";
    case Amazfish::Info::INFO_STEPS:
        return "7342";
    case Amazfish::Info::INFO_HEARTRATE:
        return "72";
    case Amazfish::Info::INFO_SPO2:
        return "98";
    default:
        return QString();
    }
}

QStringList DemoDevice::supportedDisplayItems() const
{
    return { "status", "pai", "hr", "workout", "weather", "alarm", "music", "timer", "settings" };
}

QBLEService* DemoDevice::drv_createService(const QString& uuid, const QString& path)
{
    Q_UNUSED(uuid);
    Q_UNUSED(path);
    return nullptr;
}

bool DemoDevice::insert(const QString& table, const QStringList& fieldNames, const QList<QVariant>& values)
{
    QStringList placeholders;
    for (int i = 0; i < fieldNames.size(); i++) {
        placeholders << "?";
    }
    QSqlQuery query;
    query.prepare(QString("INSERT INTO %1 (%2) VALUES (%3)").arg(table, fieldNames.join(", "), placeholders.join(", ")));
    for (const QVariant& value : values) {
        // Dates as text in the format the UI compares, see Database::dateTimeToText()
        if (value.userType() == QMetaType::QDateTime) {
            query.addBindValue(Database::dateTimeToText(value.toDateTime()));
        } else if (value.userType() == QMetaType::QDate) {
            query.addBindValue(value.toDate().toString(Qt::ISODate));
        } else {
            query.addBindValue(value);
        }
    }
    if (!query.exec()) {
        qWarning() << Q_FUNC_INFO << table << query.lastError().text();
        return false;
    }
    return true;
}

// One week of made-up data up to now. It has no randomness, so screenshots only change with the date.
void DemoDevice::addSampleData()
{
    qDebug() << Q_FUNC_INFO;

    auto config = AmazfishConfig::instance();
    uint userId = qHash(config->profileName());
    uint deviceId = qHash(config->pairedAddress());

    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();

    const QDateTime now = QDateTime::currentDateTime();
    const QDate firstDay = now.date().addDays(-6);
    const QStringList activityFields = { "timestamp", "timestamp_dt", "device_id", "user_id", "raw_intensity", "steps",
        "raw_kind", "heartrate" };

    // Sleep of each night, by the date of its evening, in minutes, and its stages, as a Zepp OS watch reports it
    struct Night {
        QDateTime start;
        QDateTime end;
        int light = 0;
        int deep = 0;
        int rem = 0;
        int awake = 0;
        QList<Database::SleepStage> stages;
    };
    QMap<QDate, Night> nights;

    for (int day = 0; day < 7; ++day) {
        const QDate date = firstDay.addDays(day);

        // Activity per minute, close to a real watch: sleep from about 22:30-23:15 to 6:00-6:40, walks of a length
        // that changes from day to day (3000-10000 steps a day), little movement otherwise
        const int sleepStart = 22 * 60 + 30 + (day * 17) % 45;
        const int sleepEnd = 6 * 60 + (day * 13) % 40;
        const int morningWalk = 10 + (day * 7) % 20;
        const int lunchWalk = (day * 11) % 30;
        const int eveningWalk = (day * 23) % 50;
        for (int minute = 0; minute < 24 * 60; ++minute) {
            const QDateTime time(date, QTime(minute / 60, minute % 60));
            if (time > now) {
                break;
            }
            bool inBed = minute >= sleepStart || minute < sleepEnd;
            // awake for 4-10 minutes at about 3:00
            const int wakeUp = 3 * 60 + (day * 7) % 30;
            bool asleep = inBed && !(minute >= wakeUp && minute < wakeUp + 4 + day % 3 * 3);
            bool walking = (minute >= 7 * 60 + 30 && minute < 7 * 60 + 30 + morningWalk)
                || (minute >= 12 * 60 && minute < 12 * 60 + lunchWalk)
                || (minute >= 17 * 60 + 30 && minute < 17 * 60 + 30 + eveningWalk);
            int kind = 1;
            int steps = 0;
            int intensity = 15 + (minute * 7) % 20;
            int heartrate = 74 + (minute * 7) % 13;
            if (inBed) {
                Night& night = nights[minute < 12 * 60 ? date.addDays(-1) : date];
                if (!night.start.isValid()) {
                    night.start = time;
                }
                night.end = time.addSecs(60);
                // the stage of the minute: a new one when the type changes, else the last one gets longer
                ActivityKind::Type stage = ActivityKind::AwakeSleep;
                if (asleep) {
                    if (((minute + 60) / 45) % 3 == 0) {
                        stage = ActivityKind::DeepSleep;
                    } else if (minute < sleepEnd && ((minute + 60) / 45) % 3 == 2) {
                        stage = ActivityKind::REMSleep;
                    } else {
                        stage = ActivityKind::LightSleep;
                    }
                }
                if (night.stages.isEmpty() || night.stages.last().type != stage) {
                    night.stages.append({ time.time(), time.time(), stage });
                }
                night.stages.last().stageEnd = time.addSecs(60).time();
                if (!asleep) {
                    night.awake++;
                    intensity = 20 + minute % 10;
                    heartrate = 62 + minute % 5;
                }
            }
            if (asleep) {
                kind = ((minute + 60) / 45) % 3 == 0 ? DEEP_SLEEP : LIGHT_SLEEP;
                intensity = 2 + minute % 3;
                heartrate = kind == DEEP_SLEEP ? 50 + minute % 5 : 55 + minute % 7;
                Night& night = nights[minute < 12 * 60 ? date.addDays(-1) : date];
                if (kind == DEEP_SLEEP) {
                    night.deep++;
                } else if (minute < sleepEnd && ((minute + 60) / 45) % 3 == 2) {
                    // the activity has no REM kind: a part of the light sleep in the morning is REM in the session
                    night.rem++;
                } else {
                    night.light++;
                }
            } else if (walking) {
                steps = 95 + (minute % 7) * 3;
                intensity = 60 + minute % 20;
                heartrate = 100 + (minute * 3) % 20;
            } else if (minute % 11 == 0) {
                steps = 5 + (minute * 13) % 30;
            }
            insert("mi_band_activity", activityFields,
                { time.toMSecsSinceEpoch() / 1000, time, deviceId, userId, intensity, steps, kind, heartrate });
        }

        // Measurements every hour
        for (int hour = 0; hour < 24; ++hour) {
            const QDateTime time(date, QTime(hour, 0));
            if (time > now) {
                break;
            }
            qint64 seconds = time.toMSecsSinceEpoch() / 1000;
            insert("info_log", { "timestamp", "timestamp_dt", "key", "value" },
                { seconds, time, int(Amazfish::Info::INFO_BATTERY), battery(day * 24 + hour) });
            insert("hrv", { "hrv_timestamp", "hrv_timestamp_dt", "hrv_value" }, { seconds, time, 35 + (hour * 7) % 25 });
            insert("temperature",
                { "temperature_timestamp", "temperature_timestamp_dt", "temperature_value", "temperature_location",
                    "temperature_type" },
                { seconds, time, 36.3 + (hour % 5) / 10.0, "wrist", "skin" });
            insert("stress", { "stress_timestamp", "stress_timestamp_dt", "stress_value", "stress_type" },
                { seconds, time, 20 + (hour * 13) % 45, 1 });
            if (hour % 2 == 0) {
                insert("spo2", { "spo2_timestamp", "spo2_timestamp_dt", "spo2_automatic", "spo2_value" },
                    { seconds, time, true, 95 + hour % 4 });
            }
        }

        // Once a day
        const QDateTime morning(date, QTime(6, 30));
        if (morning <= now) {
            insert("spo2sleep",
                { "spo2sleep_timestamp", "spo2sleep_timestamp_dt", "spo2sleep_value", "spo2sleep_duration",
                    "spo2sleep_high", "spo2sleep_low", "spo2sleep_quality" },
                { morning.toMSecsSinceEpoch() / 1000, morning, 96, 420, "99", "91", "good" });
        }
        const QDateTime noon(date, QTime(12, 0));
        if (noon <= now) {
            insert("stress", { "stress_timestamp", "stress_timestamp_dt", "stress_value", "stress_type" },
                { noon.toMSecsSinceEpoch() / 1000, noon, 35, 2 });
        }
        insert("pai",
            { "pai_date", "pai_low", "pai_moderate", "pai_high", "pai_low_time", "pai_moderate_time", "pai_high_time",
                "pai_today", "pai_total" },
            { date, 2.5, 5.0, 1.5, 30, 20, 5, 8.0 + day, 60.0 + day * 4 });
    }

    for (auto it = nights.constBegin(); it != nights.constEnd(); ++it) {
        const Night& night = it.value();
        insert("sleep_session",
            { "sleep_session_timestamp", "sleep_midnight_timestamp", "sleep_start", "sleep_end", "avg_hr", "score",
                "light_sleep_duration", "deep_sleep_duration", "rem_sleep_duration", "awake_duration" },
            { night.start.toMSecsSinceEpoch() / 1000, QDateTime(it.key(), QTime(0, 0)).toMSecsSinceEpoch() / 1000,
                night.start.time().msecsSinceStartOfDay() / 1000, night.end.time().msecsSinceStartOfDay() / 1000, 54,
                80, night.light, night.deep, night.rem, night.awake });
        QSqlQuery query("SELECT last_insert_rowid()");
        const qlonglong sessionId = query.next() ? query.value(0).toLongLong() : 0;
        for (const Database::SleepStage& stage : night.stages) {
            insert("sleep_stage", { "sleep_session_id", "stage_start", "stage_end", "stage_type" },
                { sessionId, stage.stageStart.msecsSinceStartOfDay() / 1000,
                    stage.stageEnd.msecsSinceStartOfDay() / 1000, stage.type });
        }
    }

    // Four sports sessions around Prague, the last one in an earlier month: days ago, start hour, minutes, kind, name, center of the loop, loop radius,
    // height of the hill, heart rate after the warm-up, kcal per minute
    struct Sport {
        int daysAgo;
        int startHour;
        int minutes;
        ActivityKind::Type kind;
        const char* name;
        double latitude;
        double longitude;
        double radius;
        double hillMeters;
        int workHeartRate;
        int kcalPerMinute;
    };
    const Sport sports[] = {
        { 1, 18, 45, ActivityKind::Running, "Evening run", 50.1055, 14.4200, 0.0135, 60, 152, 11 },
        { 3, 12, 70, ActivityKind::Walking, "Lunch walk", 50.0870, 14.4210, 0.0080, 35, 108, 5 },
        { 5, 17, 80, ActivityKind::Cycling, "Bike ride", 50.0700, 14.4000, 0.0430, 120, 138, 9 },
        { 36, 9, 150, ActivityKind::Hiking, "Hike", 50.0450, 14.3600, 0.0145, 250, 118, 6 },
    };
    for (const Sport& sport : sports) {
        const QDateTime start(now.date().addDays(-sport.daysAgo), QTime(sport.startHour, 0));
        const QDateTime end = start.addSecs(sport.minutes * 60);
        const DemoTrack track = demoTrack(start, sport.minutes, sport.latitude, sport.longitude, sport.radius,
            sport.hillMeters, sport.workHeartRate, sport.kcalPerMinute);
        insert("sports_data",
            { "name", "version", "start_timestamp", "start_timestamp_dt", "end_timestamp", "end_timestamp_dt", "kind",
                "base_longitude", "base_latitude", "base_altitude", "device_id", "user_id", "gpx" },
            { sport.name, 1, start.toMSecsSinceEpoch() / 1000, start, end.toMSecsSinceEpoch() / 1000, end,
                int(sport.kind), sport.longitude, sport.latitude, 200.0, deviceId, userId, track.gpx });
        QSqlQuery query("SELECT last_insert_rowid()");
        const qlonglong sportId = query.next() ? query.value(0).toLongLong() : 0;
        for (const DemoMeta& meta : track.meta) {
            insert("sports_meta", { "sport_id", "key", "value", "unit" },
                { sportId, meta.key, QString::number(meta.value), meta.unit });
        }
    }

    db.commit();
}
