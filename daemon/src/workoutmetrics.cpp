#include "workoutmetrics.h"

#include <QDateTime>
#include <QGeoCoordinate>
#include <QString>
#include <QStringList>
#include <algorithm>
#include <cmath>
#include <map>

// Other keys that devices use for the same value, so it is not added twice
static const std::map<QString, QStringList> OtherKeyNames = {
    { "ascentMeters", { "elevationGain" } }, // ZeppOS
    { "descentMeters", { "elevationLoss" } }, // ZeppOS
    { "averageKMPaceSeconds", { "paceAvg" } }, // ZeppOS
    { "averageHR", { "avgHeartRate" } }, // old Bangle.js rows
    { "maxHR", { "maxHeartRate" } }, // old Bangle.js rows
};

// MET values from the Compendium of Physical Activities (Ainsworth et al. 2011), https://pacompendium.com
static const std::map<ActivityKind::Type, double> ActivityKindToMet = {
    { ActivityKind::Walking, 3.5 },
    { ActivityKind::IndoorWalking, 3.0 },
    { ActivityKind::Hiking, 6.0 },
    { ActivityKind::Running, 9.8 },
    { ActivityKind::Treadmill, 8.0 },
    { ActivityKind::Cycling, 7.5 },
    { ActivityKind::IndoorCycling, 7.0 },
    { ActivityKind::Swimming, 7.0 },
    { ActivityKind::EllipticalTrainer, 5.0 },
    { ActivityKind::RowingMachine, 7.0 },
    { ActivityKind::JumpRope, 11.0 },
    { ActivityKind::Yoga, 2.5 },
    { ActivityKind::StrengthTraining, 5.0 },
};
static const double DefaultMet = 4.0;

// A GPS point that implies a higher speed (m/s) is a GPS jump and is dropped.
// About 12 m/s is the fastest human sprint; 25 m/s (90 km/h) is a fast downhill on a bike.
static const std::map<ActivityKind::Type, double> ActivityKindToMaxSpeed = {
    { ActivityKind::Walking, 12 },
    { ActivityKind::Running, 12 },
    { ActivityKind::Hiking, 12 },
    { ActivityKind::MountainHike, 12 },
    { ActivityKind::CrossCountryRunning, 12 },
    { ActivityKind::Cycling, 25 },
    { ActivityKind::EBike, 25 },
    { ActivityKind::BikeCommute, 25 },
    { ActivityKind::Handcycling, 25 },
};
static const double DefaultMaxSpeed = 50;

static const double MinGpsStepMeters = 5;
static const double StrideFactor = 0.43; // stride = 0.43 x height, as Gadgetbridge
static const qint64 SpeedWindowMsecs = 60000;
static const qint64 MaxGapMsecs = 30000;
static const double BarometerThresholdMeters = 2;
static const double GpsThresholdMeters = 10;
static const qint64 BarometerWarmUpMsecs = 60000;
static const int KeytelMinHeartRate = 90;

static bool hasValue(ActivitySummary& summary, const QString& key)
{
    QStringList keys = { key };
    auto other = OtherKeyNames.find(key);
    if (other != OtherKeyNames.end()) {
        keys.append(other->second);
    }
    for (const QString& name : keys) {
        if (summary.metaData(name).key == name) {
            return true;
        }
    }
    return false;
}

static void addIfMissing(ActivitySummary& summary, const QString& key, double value, int decimals, const QString& unit)
{
    if (!hasValue(summary, key)) {
        summary.addMetaData(key, QString::number(value, 'f', decimals), unit);
    }
}

WorkoutMetrics::WorkoutMetrics(const QList<ActivityCoordinate>& track, const Profile& profile, ActivityKind::Type kind)
    : m_track(track)
    , m_profile(profile)
    , m_kind(kind)
{
}

void WorkoutMetrics::fillMissing(ActivitySummary& summary) const
{
    if (m_track.size() < 2) {
        return;
    }

    // Bangle.js has no pause events, so the active time is the whole workout.
    double seconds = m_track.first().timeStamp().msecsTo(m_track.last().timeStamp()) / 1000.0;
    if (hasValue(summary, "activeSeconds")) {
        seconds = summary.metaData("activeSeconds").value.toDouble();
    } else {
        summary.addMetaData("activeSeconds", QString::number(seconds, 'f', 0), "seconds");
    }

    QList<DistancePoint> distance = gpsDistance();
    if (distance.size() < 2) {
        distance = stepsDistance();
    }
    double meters = 0;
    if (hasValue(summary, "distanceMeters")) {
        meters = summary.metaData("distanceMeters").value.toDouble();
    } else if (distance.size() >= 2) {
        meters = distance.last().meters;
        summary.addMetaData("distanceMeters", QString::number(meters, 'f', 0), "meters");
    }
    if (meters > 0 && seconds > 0) {
        double speed = meters / seconds;
        addIfMissing(summary, "averageSpeed", speed, 2, "meters_second");
        addIfMissing(summary, "averageKMPaceSeconds", 1000 / speed, 0, "seconds_km");
    }
    double bestSpeed = maxSpeed(distance);
    if (bestSpeed > 0) {
        addIfMissing(summary, "maxSpeed", bestSpeed, 2, "meters_second");
    }

    double ascent = 0;
    double descent = 0;
    if (ascentDescent(ascent, descent)) {
        addIfMissing(summary, "ascentMeters", ascent, 0, "meters");
        addIfMissing(summary, "descentMeters", descent, 0, "meters");
    }

    QList<ActivityCoordinate> altitudes = altitudePoints();
    if (!altitudes.isEmpty()) {
        double minAltitude = altitudes.first().coordinate().altitude();
        double maxAltitude = minAltitude;
        double sumAltitude = 0;
        for (const ActivityCoordinate& point : altitudes) {
            double altitude = point.coordinate().altitude();
            minAltitude = std::min(minAltitude, altitude);
            maxAltitude = std::max(maxAltitude, altitude);
            sumAltitude += altitude;
        }
        addIfMissing(summary, "minAltitude", minAltitude, 1, "meters");
        addIfMissing(summary, "maxAltitude", maxAltitude, 1, "meters");
        addIfMissing(summary, "avgAltitude", sumAltitude / altitudes.size(), 1, "meters");
    }

    int steps = 0;
    for (const ActivityCoordinate& point : m_track) {
        steps += point.steps();
    }
    if (steps > 0 && seconds > 0) {
        addIfMissing(summary, "stepsAvgCadence", steps / (seconds / 60), 0, "steps_min");
    }

    // The average heart rate is weighted by time; a gap longer than 30 s does not count.
    double heartRateSum = 0;
    double heartRateSeconds = 0;
    int maxHeartRate = 0;
    for (int i = 0; i < m_track.size(); i++) {
        int heartRate = m_track.at(i).heartRate();
        if (heartRate <= 0) {
            continue;
        }
        maxHeartRate = std::max(maxHeartRate, heartRate);
        if (i == 0) {
            continue;
        }
        qint64 msecs = m_track.at(i - 1).timeStamp().msecsTo(m_track.at(i).timeStamp());
        if (msecs > 0 && msecs <= MaxGapMsecs) {
            heartRateSum += heartRate * msecs / 1000.0;
            heartRateSeconds += msecs / 1000.0;
        }
    }
    if (heartRateSeconds > 0) {
        addIfMissing(summary, "averageHR", heartRateSum / heartRateSeconds, 0, "bpm");
    }
    if (maxHeartRate > 0) {
        addIfMissing(summary, "maxHR", maxHeartRate, 0, "bpm");
    }

    addIfMissing(summary, "caloriesBurnt", calories(), 0, "calories");
}

// Distance along the GPS points. A point closer than 5 m to the last one is noise,
// a point that needs a speed over the limit of the activity kind is a GPS jump.
QList<WorkoutMetrics::DistancePoint> WorkoutMetrics::gpsDistance() const
{
    double speedLimit = DefaultMaxSpeed;
    auto limit = ActivityKindToMaxSpeed.find(m_kind);
    if (limit != ActivityKindToMaxSpeed.end()) {
        speedLimit = limit->second;
    }

    QList<DistancePoint> distance;
    QGeoCoordinate last;
    double total = 0;
    for (const ActivityCoordinate& point : m_track) {
        QGeoCoordinate coordinate = point.coordinate();
        if (!coordinate.isValid()) {
            continue;
        }
        qint64 msecs = point.timeStamp().toMSecsSinceEpoch();
        if (distance.isEmpty()) {
            distance.append({ msecs, 0 });
            last = coordinate;
            continue;
        }
        double meters = last.distanceTo(coordinate);
        double seconds = (msecs - distance.last().msecs) / 1000.0;
        if (meters < MinGpsStepMeters || seconds <= 0 || meters / seconds > speedLimit) {
            continue;
        }
        total += meters;
        distance.append({ msecs, total });
        last = coordinate;
    }
    return distance;
}

QList<WorkoutMetrics::DistancePoint> WorkoutMetrics::stepsDistance() const
{
    double stride = StrideFactor * m_profile.heightCm / 100;
    QList<DistancePoint> distance;
    double total = 0;
    for (const ActivityCoordinate& point : m_track) {
        total += point.steps() * stride;
        distance.append({ point.timeStamp().toMSecsSinceEpoch(), total });
    }
    if (total <= 0) {
        distance.clear();
    }
    return distance;
}

// The best average speed over 60 s, so one GPS jump or catch-up does not count.
double WorkoutMetrics::maxSpeed(const QList<DistancePoint>& distance) const
{
    double best = 0;
    int start = 0;
    for (int end = 1; end < distance.size(); end++) {
        while (start + 1 < end && distance.at(end).msecs - distance.at(start + 1).msecs >= SpeedWindowMsecs) {
            start++;
        }
        qint64 msecs = distance.at(end).msecs - distance.at(start).msecs;
        if (msecs < SpeedWindowMsecs) {
            continue;
        }
        double speed = (distance.at(end).meters - distance.at(start).meters) * 1000 / msecs;
        best = std::max(best, speed);
    }
    return best;
}

// Points with altitude. The barometer is used when there is one: it is more precise than GPS
// and one source does not give jumps between two altitude levels.
QList<ActivityCoordinate> WorkoutMetrics::altitudePoints() const
{
    bool barometer = false;
    for (const ActivityCoordinate& point : m_track) {
        if (point.altitudeSource() == ActivityCoordinate::BarometerAltitude) {
            barometer = true;
            break;
        }
    }

    QList<ActivityCoordinate> points;
    for (const ActivityCoordinate& point : m_track) {
        if (std::isnan(point.coordinate().altitude())) {
            continue;
        }
        if (barometer && point.altitudeSource() != ActivityCoordinate::BarometerAltitude) {
            continue;
        }
        if (!barometer && !point.coordinate().isValid()) {
            continue;
        }
        points.append(point);
    }
    return points;
}

// Median of 5 points, then a climb or a descent counts only when it is longer than the threshold.
bool WorkoutMetrics::ascentDescent(double& ascent, double& descent) const
{
    QList<ActivityCoordinate> points = altitudePoints();
    if (points.isEmpty()) {
        return false;
    }
    bool barometer = points.first().altitudeSource() == ActivityCoordinate::BarometerAltitude;
    double threshold = barometer ? BarometerThresholdMeters : GpsThresholdMeters;

    QList<double> altitudes;
    QDateTime start = points.first().timeStamp();
    for (const ActivityCoordinate& point : points) {
        // The barometer altitude rises while the sensor warms up at the start.
        if (barometer && start.msecsTo(point.timeStamp()) < BarometerWarmUpMsecs) {
            continue;
        }
        altitudes.append(point.coordinate().altitude());
    }
    if (altitudes.size() < 2) {
        return false;
    }

    // The window is smaller at both ends, so it stays centered on the point.
    QList<double> smooth;
    for (int i = 0; i < altitudes.size(); i++) {
        int half = std::min({ 2, i, int(altitudes.size()) - 1 - i });
        QList<double> window = altitudes.mid(i - half, 2 * half + 1);
        std::sort(window.begin(), window.end());
        smooth.append(window.at(half));
    }

    // direction: 1 = going up, -1 = going down, 0 = not known yet
    ascent = 0;
    descent = 0;
    int direction = 0;
    double turn = smooth.first();
    double extreme = turn;
    for (double altitude : smooth) {
        if (direction == 0) {
            if (altitude - turn > threshold) {
                direction = 1;
                extreme = altitude;
            } else if (turn - altitude > threshold) {
                direction = -1;
                extreme = altitude;
            }
        } else if (direction == 1) {
            if (altitude > extreme) {
                extreme = altitude;
            } else if (extreme - altitude > threshold) {
                ascent += extreme - turn;
                turn = extreme;
                extreme = altitude;
                direction = -1;
            }
        } else {
            if (altitude < extreme) {
                extreme = altitude;
            } else if (altitude - extreme > threshold) {
                descent += turn - extreme;
                turn = extreme;
                extreme = altitude;
                direction = 1;
            }
        }
    }
    if (direction == 1) {
        ascent += extreme - turn;
    } else if (direction == -1) {
        descent += turn - extreme;
    }
    return true;
}

// Total energy in kcal. An interval with heart rate of 90 bpm or more uses Keytel et al. 2005
// (J Sports Sci 23(3):289-297); the formula is meant for exercise heart rate. Other intervals use MET x weight x hours.
double WorkoutMetrics::calories() const
{
    double met = DefaultMet;
    auto value = ActivityKindToMet.find(m_kind);
    if (value != ActivityKindToMet.end()) {
        met = value->second;
    }

    double weight = m_profile.weightKg;
    double age = m_profile.age;
    double kcal = 0;
    for (int i = 1; i < m_track.size(); i++) {
        qint64 msecs = m_track.at(i - 1).timeStamp().msecsTo(m_track.at(i).timeStamp());
        // a longer gap is a pause, or a jump of the watch clock (reset to 1970 after a flat battery)
        if (msecs <= 0 || msecs > MaxGapMsecs) {
            continue;
        }
        double minutes = msecs / 60000.0;
        int heartRate = m_track.at(i).heartRate();
        if (heartRate >= KeytelMinHeartRate) {
            double kjPerMinute;
            if (m_profile.female) {
                kjPerMinute = -20.4022 + 0.4472 * heartRate - 0.1263 * weight + 0.074 * age;
            } else {
                kjPerMinute = -55.0969 + 0.6309 * heartRate + 0.1988 * weight + 0.2017 * age;
            }
            kcal += std::max(0.0, kjPerMinute / 4.184) * minutes;
        } else {
            kcal += met * weight * minutes / 60;
        }
    }
    return kcal;
}
