#ifndef GPXCOURSECONVERTER_H
#define GPXCOURSECONVERTER_H

#include <QByteArray>
#include <QString>

// Converts a GPX track, or a route when the file has no track, into a FIT course for a
// Garmin watch or bike computer. Only the first track is used, with all its segments one
// after the other. GPX files from route planners rarely have times, so the times of the
// course are made up from the distance and a speed for the sport: the device uses them
// for the virtual partner. Points the shape does not need are left out, and waypoints
// near the course become course points.
namespace GpxCourseConverter {

// FIT sport values.
enum Sport {
    Generic = 0,
    Running = 1,
    Cycling = 2,
    Walking = 11,
    Hiking = 17
};

struct Course {
    QByteArray fit;
    QString name;
    int sport = Generic;
    // Points sent, after thinning, and points in the file.
    int points = 0;
    int originalPoints = 0;
    // GPX waypoints near the course, sent as course points.
    int coursePoints = 0;
    double distanceM = 0.0;
    // -1 when the file has no elevation.
    int ascentM = -1;
    int descentM = -1;
};

// A quick look at the start of the file, before it is parsed.
bool looksLikeGpx(const QByteArray &bytes);

// false when the file is not GPX or has fewer than two usable points; error then says
// why, for the log. fallbackName is used when the file names no track, route or
// metadata, startUnix is the time the course starts.
bool convert(const QByteArray &gpx, const QString &fallbackName, qint64 startUnix, Course &course,
             QString *error = nullptr);

}

#endif // GPXCOURSECONVERTER_H
