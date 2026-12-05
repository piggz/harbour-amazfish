#ifndef WORKOUTMETRICS_H
#define WORKOUTMETRICS_H

#include <QList>

#include "activitycoordinate.h"
#include "activitykind.h"
#include "activitysummary.h"

// Computes workout values from the track and the user profile.
// It only adds values that the watch did not send.
class WorkoutMetrics {
public:
    struct Profile {
        double weightKg = 70;
        double heightCm = 170;
        int age = 30;
        bool female = false;
    };

    WorkoutMetrics(const QList<ActivityCoordinate>& track, const Profile& profile, ActivityKind::Type kind);

    void fillMissing(ActivitySummary& summary) const;

private:
    struct DistancePoint {
        qint64 msecs;
        double meters;
    };

    QList<DistancePoint> gpsDistance() const;
    QList<DistancePoint> stepsDistance() const;
    double maxSpeed(const QList<DistancePoint>& distance) const;
    QList<ActivityCoordinate> altitudePoints() const;
    bool ascentDescent(double& ascent, double& descent) const;
    double calories() const;

    QList<ActivityCoordinate> m_track;
    Profile m_profile;
    ActivityKind::Type m_kind;
};

#endif // WORKOUTMETRICS_H
