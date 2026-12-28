#include "gpxcourseconverter.h"
#include "fitfilewriter.h"

#include <QPair>
#include <QStringList>
#include <QVector>
#include <QXmlStreamReader>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace {

const int MaxFileSize = 20 * 1024 * 1024;
const int MaxPoints = 100000;
// Bytes of the course name field, with its terminating zero.
const int MaxNameSize = 48;
// Elevation changes smaller than this are noise, not climbing.
const double AscentThreshold = 3.0;
// Thinning: a point is left out when the course stays this close to it without it,
// sideways and in elevation. Recorded tracks have a point every second or two, and each
// point adds to the transfer time.
const double ThinHorizontal = 3.0;
const double ThinVertical = 2.0;
// A GPX waypoint becomes a course point when the course passes this close to it.
const double MaxWaypointOffset = 100.0;
const int MaxCoursePoints = 100;
const int MaxWaypoints = 1000;
// Bytes of a course point name field, with its terminating zero.
const int CoursePointNameSize = 32;

// FIT messages, fields and values, see the profile in the FIT SDK.
const quint16 MesgFileId = 0;
const quint16 MesgLap = 19;
const quint16 MesgRecord = 20;
const quint16 MesgEvent = 21;
const quint16 MesgCourse = 31;
const quint16 MesgCoursePoint = 32;
const quint8 FieldTimestamp = 253;
const quint8 FieldMessageIndex = 254;
const quint8 FileTypeCourse = 6;
const quint16 ManufacturerDevelopment = 255;
const quint8 EventTimer = 0;
const quint8 EventTypeStart = 0;
const quint8 EventTypeStopDisableAll = 9;
const quint16 InvalidUInt16 = 0xFFFF;

// Local message types used in the file.
enum Local : quint8 {
    LocalFileId,
    LocalCourse,
    LocalLap,
    LocalEvent,
    LocalRecord,
    LocalCoursePoint
};

struct Point {
    double lat;
    double lon;
    double ele; // NaN when the point has none
};

struct Waypoint {
    Point point;
    QString name;
    QString symbol; // <sym> and <type> together
};

// A waypoint placed on the course.
struct CoursePoint {
    double along; // metres from the start
    const Waypoint *waypoint;
};

// East and north metres from a to b on the WGS84 ellipsoid, with its radii of curvature at
// latitude refLat. For the short distances within a course this is the geodesic; a sphere
// would come out 0.3 % short in Finland.
void offset(const Point &a, const Point &b, double refLat, double &east, double &north)
{
    const double semiMajor = 6378137.0;
    const double flattening = 1 / 298.257223563;
    const double e2 = flattening * (2 - flattening);
    const double lat = qDegreesToRadians(refLat);
    const double sinLat = std::sin(lat);
    const double w = std::sqrt(1 - e2 * sinLat * sinLat);
    const double meridian = semiMajor * (1 - e2) / (w * w * w);
    const double primeVertical = semiMajor / w;
    double dLon = b.lon - a.lon;
    if (dLon > 180.0)
        dLon -= 360.0;
    else if (dLon < -180.0)
        dLon += 360.0;
    north = meridian * qDegreesToRadians(b.lat - a.lat);
    east = primeVertical * std::cos(lat) * qDegreesToRadians(dLon);
}

double distance(const Point &a, const Point &b)
{
    double east, north;
    offset(a, b, (a.lat + b.lat) / 2, east, north);
    return std::hypot(east, north);
}

// Where p is closest to the segment from a to b: the fraction t of the way (0 to 1) and
// the distance from p in metres.
void project(const Point &a, const Point &b, const Point &p, double &t, double &away)
{
    double bx, by, px, py;
    offset(a, b, a.lat, bx, by);
    offset(a, p, a.lat, px, py);
    const double length2 = bx * bx + by * by;
    t = length2 > 0 ? qBound(0.0, (px * bx + py * by) / length2, 1.0) : 0.0;
    away = std::hypot(px - t * bx, py - t * by);
}

// Douglas-Peucker on position and elevation: the indexes of the points to keep, first and
// last always. along is the distance of each point from the start.
QVector<int> thin(const QVector<Point> &points, const QVector<double> &along, bool hasElevation)
{
    const int count = points.size();
    QVector<bool> keep(count, false);
    keep[0] = true;
    keep[count - 1] = true;
    QVector<QPair<int, int>> spans;
    spans.append(qMakePair(0, count - 1));
    while (!spans.isEmpty()) {
        const QPair<int, int> span = spans.takeLast();
        const int first = span.first;
        const int last = span.second;
        if (last - first < 2)
            continue;
        const Point &a = points.at(first);
        const Point &b = points.at(last);
        const double length = along.at(last) - along.at(first);
        double worst = 0.0;
        int worstIndex = -1;
        for (int i = first + 1; i < last; ++i) {
            double t, away;
            project(a, b, points.at(i), t, away);
            double score = away / ThinHorizontal;
            if (hasElevation && !std::isnan(a.ele) && !std::isnan(b.ele) && !std::isnan(points.at(i).ele)) {
                const double f = length > 0 ? (along.at(i) - along.at(first)) / length : 0.0;
                const double expected = a.ele + f * (b.ele - a.ele);
                score = std::max(score, std::abs(points.at(i).ele - expected) / ThinVertical);
            }
            if (score > worst) {
                worst = score;
                worstIndex = i;
            }
        }
        if (worst > 1.0) {
            keep[worstIndex] = true;
            spans.append(qMakePair(first, worstIndex));
            spans.append(qMakePair(worstIndex, last));
        }
    }
    QVector<int> kept;
    for (int i = 0; i < count; ++i) {
        if (keep.at(i))
            kept.append(i);
    }
    return kept;
}

// GPX does not fix the words of <type>: Strava, Garmin and others write e.g. "cycling",
// "running", "hiking".
int sportFromType(const QString &type)
{
    const QString t = type.toLower();
    if (t.contains(QLatin1String("cycl")) || t.contains(QLatin1String("bik")) || t.contains(QLatin1String("ride"))
        || t.contains(QLatin1String("mtb")) || t.contains(QLatin1String("gravel")))
        return GpxCourseConverter::Cycling;
    if (t.contains(QLatin1String("run")))
        return GpxCourseConverter::Running;
    if (t.contains(QLatin1String("hik")))
        return GpxCourseConverter::Hiking;
    if (t.contains(QLatin1String("walk")))
        return GpxCourseConverter::Walking;
    return GpxCourseConverter::Generic;
}

// Metres per second for the made up times.
double speedForSport(int sport)
{
    switch (sport) {
    case GpxCourseConverter::Cycling:
        return 5.5; // about 20 km/h
    case GpxCourseConverter::Running:
        return 2.8; // about 10 km/h
    case GpxCourseConverter::Hiking:
        return 1.1; // about 4 km/h
    default:
        return 1.4; // walking, about 5 km/h
    }
}

// Reads a <trkpt> or <rtept> up to its end element. A point without a valid position is
// left out.
void readPoint(QXmlStreamReader &xml, QVector<Point> &points)
{
    const QXmlStreamAttributes attributes = xml.attributes();
    bool latOk = false;
    bool lonOk = false;
    Point point;
    point.lat = attributes.value(QLatin1String("lat")).toDouble(&latOk);
    point.lon = attributes.value(QLatin1String("lon")).toDouble(&lonOk);
    point.ele = qQNaN();
    while (xml.readNextStartElement()) {
        if (xml.name() == QLatin1String("ele")) {
            bool ok = false;
            const double ele = xml.readElementText().trimmed().toDouble(&ok);
            if (ok && std::isfinite(ele))
                point.ele = ele;
        } else {
            xml.skipCurrentElement();
        }
    }
    if (latOk && lonOk && std::isfinite(point.lat) && std::isfinite(point.lon) && std::abs(point.lat) <= 90.0
        && std::abs(point.lon) <= 180.0)
        points.append(point);
}

// Reads a <wpt> up to its end element. false when it has no valid position.
bool readWaypoint(QXmlStreamReader &xml, Waypoint &waypoint)
{
    const QXmlStreamAttributes attributes = xml.attributes();
    bool latOk = false;
    bool lonOk = false;
    waypoint.point.lat = attributes.value(QLatin1String("lat")).toDouble(&latOk);
    waypoint.point.lon = attributes.value(QLatin1String("lon")).toDouble(&lonOk);
    waypoint.point.ele = qQNaN();
    while (xml.readNextStartElement()) {
        if (xml.name() == QLatin1String("name"))
            waypoint.name = xml.readElementText(QXmlStreamReader::SkipChildElements).simplified();
        else if (xml.name() == QLatin1String("sym") || xml.name() == QLatin1String("type"))
            waypoint.symbol += QLatin1Char(' ') + xml.readElementText(QXmlStreamReader::SkipChildElements);
        else
            xml.skipCurrentElement();
    }
    return latOk && lonOk && std::isfinite(waypoint.point.lat) && std::isfinite(waypoint.point.lon)
        && std::abs(waypoint.point.lat) <= 90.0 && std::abs(waypoint.point.lon) <= 180.0;
}

// FIT course point type from the GPX symbol or type, e.g. Garmin's "Summit" or
// "Drinking Water". Generic when nothing matches.
quint8 coursePointType(const QString &symbol)
{
    const QString s = symbol.toLower();
    auto has = [&s](const char *word) { return s.contains(QLatin1String(word)); };
    if (has("summit") || has("peak"))
        return 1;
    if (has("valley"))
        return 2;
    if (has("water") || has("drink"))
        return 3;
    if (has("food") || has("restaurant") || has("caf"))
        return 4;
    if (has("danger") || has("caution"))
        return 5;
    if (has("first aid") || has("medical") || has("hospital"))
        return 9;
    if (has("camp"))
        return 27;
    if (has("shelter") || has("hut"))
        return 36;
    if (has("scenic") || has("overlook") || has("view"))
        return 38;
    if (has("toilet") || has("restroom"))
        return 39;
    if (has("tunnel"))
        return 44;
    if (has("bridge"))
        return 45;
    if (has("crossing"))
        return 47;
    if (has("shop") || has("store"))
        return 48;
    return 0;
}

quint16 altitudeValue(double ele)
{
    if (std::isnan(ele))
        return InvalidUInt16;
    // Scale 5, offset 500: -500 m to 12606 m.
    return quint16(qBound(0.0, std::round((ele + 500.0) * 5.0), 65534.0));
}

} // namespace

bool GpxCourseConverter::looksLikeGpx(const QByteArray &bytes)
{
    return bytes.left(4096).contains("<gpx");
}

bool GpxCourseConverter::convert(const QByteArray &gpx, const QString &fallbackName, qint64 startUnix,
                                 Course &course, QString *error)
{
    auto fail = [error](const QString &why) {
        if (error)
            *error = why;
        return false;
    };
    if (gpx.size() > MaxFileSize)
        return fail(QStringLiteral("file too large"));

    QXmlStreamReader xml(gpx);
    QStringList open; // the elements around the current one
    QVector<Point> trackPoints;
    QVector<Point> routePoints;
    QVector<Waypoint> waypoints;
    QString fileName, trackName, trackType, routeName, routeType;
    int tracks = 0;
    int routes = 0;
    bool firstTrack = false;
    bool firstRoute = false;
    bool root = true;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            const QString name = xml.name().toString();
            const QString parent = open.isEmpty() ? QString() : open.last();
            if (root) {
                if (name != QLatin1String("gpx"))
                    return fail(QStringLiteral("not GPX"));
                root = false;
            }
            if (name == QLatin1String("trk"))
                firstTrack = ++tracks == 1;
            else if (name == QLatin1String("rte"))
                firstRoute = ++routes == 1;

            if ((name == QLatin1String("trkpt") && parent == QLatin1String("trkseg") && firstTrack)
                || (name == QLatin1String("rtept") && parent == QLatin1String("rte") && firstRoute)) {
                readPoint(xml, name == QLatin1String("trkpt") ? trackPoints : routePoints);
                if (trackPoints.size() + routePoints.size() > MaxPoints)
                    return fail(QStringLiteral("more than %1 points").arg(MaxPoints));
                continue;
            }
            if (name == QLatin1String("wpt") && parent == QLatin1String("gpx")) {
                Waypoint waypoint;
                if (readWaypoint(xml, waypoint) && waypoints.size() < MaxWaypoints)
                    waypoints.append(waypoint);
                continue;
            }
            if (name == QLatin1String("name") || name == QLatin1String("type")) {
                QString *target = nullptr;
                const bool isName = name == QLatin1String("name");
                // GPX 1.1 names the file in <metadata>, GPX 1.0 right under <gpx>.
                if (parent == QLatin1String("metadata") || parent == QLatin1String("gpx"))
                    target = isName ? &fileName : nullptr;
                else if (parent == QLatin1String("trk") && firstTrack)
                    target = isName ? &trackName : &trackType;
                else if (parent == QLatin1String("rte") && firstRoute)
                    target = isName ? &routeName : &routeType;
                if (target) {
                    *target = xml.readElementText(QXmlStreamReader::SkipChildElements).simplified();
                    continue;
                }
            }
            open << name;
        } else if (xml.isEndElement()) {
            if (!open.isEmpty())
                open.removeLast();
        }
    }
    if (xml.hasError())
        return fail(QStringLiteral("not valid XML: %1").arg(xml.errorString()));

    const bool useTrack = !trackPoints.isEmpty();
    const QVector<Point> &points = useTrack ? trackPoints : routePoints;
    if (points.size() < 2)
        return fail(QStringLiteral("fewer than two points"));

    QString name = useTrack ? trackName : routeName;
    if (name.isEmpty())
        name = fileName;
    if (name.isEmpty())
        name = fallbackName;
    const int sport = sportFromType(useTrack ? trackType : routeType);
    const double speed = speedForSport(sport);

    // Distance along the course, and ascent and descent with a threshold so that noise in
    // the elevation does not add up.
    QVector<double> along(points.size());
    double total = 0.0;
    bool hasElevation = false;
    double reference = 0.0;
    double ascent = 0.0;
    double descent = 0.0;
    for (int i = 0; i < points.size(); ++i) {
        if (i > 0)
            total += distance(points.at(i - 1), points.at(i));
        along[i] = total;
        const double ele = points.at(i).ele;
        if (std::isnan(ele))
            continue;
        if (!hasElevation) {
            hasElevation = true;
            reference = ele;
        } else if (ele - reference >= AscentThreshold) {
            ascent += ele - reference;
            reference = ele;
        } else if (reference - ele >= AscentThreshold) {
            descent += reference - ele;
            reference = ele;
        }
    }

    const quint32 start = quint32(startUnix - FitFileWriter::FitEpochOffset);
    auto timeAt = [&](int i) { return start + quint32(std::llround(along.at(i) / speed)); };
    const quint32 end = timeAt(points.size() - 1);

    // Distances, times, ascent and descent above come from all points; only the shape is
    // thinned.
    const QVector<int> kept = thin(points, along, hasElevation);

    // The waypoints the course passes close by, in the order the course reaches them.
    QVector<CoursePoint> coursePoints;
    for (const Waypoint &waypoint : waypoints) {
        // A cheap test first: a segment whose ends are both well to one side of the
        // waypoint cannot come within MaxWaypointOffset of it.
        const double window = MaxWaypointOffset / 111000.0 + 0.001; // degrees of latitude
        const double lonWindow = window / std::max(0.01, std::cos(qDegreesToRadians(waypoint.point.lat)));
        double best = MaxWaypointOffset;
        double bestAlong = -1.0;
        for (int i = 0; i + 1 < points.size(); ++i) {
            const Point &a = points.at(i);
            const Point &b = points.at(i + 1);
            const Point &w = waypoint.point;
            if ((a.lat < w.lat - window && b.lat < w.lat - window) || (a.lat > w.lat + window && b.lat > w.lat + window)
                || (a.lon < w.lon - lonWindow && b.lon < w.lon - lonWindow)
                || (a.lon > w.lon + lonWindow && b.lon > w.lon + lonWindow))
                continue;
            double t, away;
            project(a, b, w, t, away);
            if (away < best) {
                best = away;
                bestAlong = along.at(i) + t * (along.at(i + 1) - along.at(i));
            }
        }
        if (bestAlong >= 0.0) {
            CoursePoint coursePoint;
            coursePoint.along = bestAlong;
            coursePoint.waypoint = &waypoint;
            coursePoints.append(coursePoint);
        }
    }
    std::stable_sort(coursePoints.begin(), coursePoints.end(),
                     [](const CoursePoint &a, const CoursePoint &b) { return a.along < b.along; });
    if (coursePoints.size() > MaxCoursePoints)
        coursePoints.resize(MaxCoursePoints);

    using Field = FitFileWriter::Field;
    FitFileWriter writer;
    QByteArray values;

    writer.define(LocalFileId, MesgFileId,
                  { { 0, 1, FitFileWriter::Enum }, // type
                    { 1, 2, FitFileWriter::UInt16 }, // manufacturer
                    { 2, 2, FitFileWriter::UInt16 }, // product
                    { 3, 4, FitFileWriter::UInt32z }, // serial number
                    { 4, 4, FitFileWriter::UInt32 } }); // time created
    FitFileWriter::putUInt8(values, FileTypeCourse);
    FitFileWriter::putUInt16(values, ManufacturerDevelopment);
    FitFileWriter::putUInt16(values, 0);
    FitFileWriter::putUInt32(values, quint32(startUnix) | 1u); // uint32z: never 0
    FitFileWriter::putUInt32(values, start);
    writer.data(LocalFileId, values);

    const int nameSize = qBound(1, name.toUtf8().size() + 1, MaxNameSize);
    writer.define(LocalCourse, MesgCourse,
                  { { 5, quint8(nameSize), FitFileWriter::String }, // name
                    { 4, 1, FitFileWriter::Enum } }); // sport
    values.clear();
    FitFileWriter::putString(values, name, nameSize);
    FitFileWriter::putUInt8(values, quint8(sport));
    writer.data(LocalCourse, values);

    writer.define(LocalLap, MesgLap,
                  { { FieldMessageIndex, 2, FitFileWriter::UInt16 },
                    { FieldTimestamp, 4, FitFileWriter::UInt32 },
                    { 2, 4, FitFileWriter::UInt32 }, // start time
                    { 3, 4, FitFileWriter::SInt32 }, // start position lat
                    { 4, 4, FitFileWriter::SInt32 }, // start position long
                    { 5, 4, FitFileWriter::SInt32 }, // end position lat
                    { 6, 4, FitFileWriter::SInt32 }, // end position long
                    { 7, 4, FitFileWriter::UInt32 }, // total elapsed time, ms
                    { 8, 4, FitFileWriter::UInt32 }, // total timer time, ms
                    { 9, 4, FitFileWriter::UInt32 }, // total distance, cm
                    { 21, 2, FitFileWriter::UInt16 }, // total ascent, m
                    { 22, 2, FitFileWriter::UInt16 }, // total descent, m
                    { 25, 1, FitFileWriter::Enum } }); // sport
    values.clear();
    FitFileWriter::putUInt16(values, 0);
    FitFileWriter::putUInt32(values, end);
    FitFileWriter::putUInt32(values, start);
    FitFileWriter::putSInt32(values, FitFileWriter::semicircles(points.first().lat));
    FitFileWriter::putSInt32(values, FitFileWriter::semicircles(points.first().lon));
    FitFileWriter::putSInt32(values, FitFileWriter::semicircles(points.last().lat));
    FitFileWriter::putSInt32(values, FitFileWriter::semicircles(points.last().lon));
    FitFileWriter::putUInt32(values, (end - start) * 1000u);
    FitFileWriter::putUInt32(values, (end - start) * 1000u);
    FitFileWriter::putUInt32(values, quint32(std::llround(total * 100.0)));
    // The device shows the ascent and descent of a course from here only, not from the points.
    FitFileWriter::putUInt16(values, hasElevation ? quint16(qMin(65534.0, std::round(ascent))) : InvalidUInt16);
    FitFileWriter::putUInt16(values, hasElevation ? quint16(qMin(65534.0, std::round(descent))) : InvalidUInt16);
    FitFileWriter::putUInt8(values, quint8(sport));
    writer.data(LocalLap, values);

    writer.define(LocalEvent, MesgEvent,
                  { { FieldTimestamp, 4, FitFileWriter::UInt32 },
                    { 0, 1, FitFileWriter::Enum }, // event
                    { 1, 1, FitFileWriter::Enum }, // event type
                    { 4, 1, FitFileWriter::UInt8 } }); // event group
    values.clear();
    FitFileWriter::putUInt32(values, start);
    FitFileWriter::putUInt8(values, EventTimer);
    FitFileWriter::putUInt8(values, EventTypeStart);
    FitFileWriter::putUInt8(values, 0);
    writer.data(LocalEvent, values);

    QVector<Field> recordFields = { { FieldTimestamp, 4, FitFileWriter::UInt32 },
                                    { 0, 4, FitFileWriter::SInt32 }, // position lat
                                    { 1, 4, FitFileWriter::SInt32 }, // position long
                                    { 5, 4, FitFileWriter::UInt32 } }; // distance, cm
    if (hasElevation)
        recordFields.append({ 2, 2, FitFileWriter::UInt16 }); // altitude
    writer.define(LocalRecord, MesgRecord, recordFields);
    for (int i : kept) {
        values.clear();
        FitFileWriter::putUInt32(values, timeAt(i));
        FitFileWriter::putSInt32(values, FitFileWriter::semicircles(points.at(i).lat));
        FitFileWriter::putSInt32(values, FitFileWriter::semicircles(points.at(i).lon));
        FitFileWriter::putUInt32(values, quint32(std::llround(along.at(i) * 100.0)));
        if (hasElevation)
            FitFileWriter::putUInt16(values, altitudeValue(points.at(i).ele));
        writer.data(LocalRecord, values);
    }

    // The timer stop comes after all points: Gadgetbridge found that some devices freeze
    // otherwise.
    values.clear();
    FitFileWriter::putUInt32(values, end);
    FitFileWriter::putUInt8(values, EventTimer);
    FitFileWriter::putUInt8(values, EventTypeStopDisableAll);
    FitFileWriter::putUInt8(values, 0);
    writer.data(LocalEvent, values);

    // Course points after the stop, as Gadgetbridge writes them.
    if (!coursePoints.isEmpty()) {
        writer.define(LocalCoursePoint, MesgCoursePoint,
                      { { FieldMessageIndex, 2, FitFileWriter::UInt16 },
                        { 1, 4, FitFileWriter::UInt32 }, // timestamp
                        { 2, 4, FitFileWriter::SInt32 }, // position lat
                        { 3, 4, FitFileWriter::SInt32 }, // position long
                        { 4, 4, FitFileWriter::UInt32 }, // distance, cm
                        { 5, 1, FitFileWriter::Enum }, // type
                        { 6, CoursePointNameSize, FitFileWriter::String } }); // name
        for (int i = 0; i < coursePoints.size(); ++i) {
            const CoursePoint &coursePoint = coursePoints.at(i);
            const Waypoint &waypoint = *coursePoint.waypoint;
            values.clear();
            FitFileWriter::putUInt16(values, quint16(i));
            FitFileWriter::putUInt32(values, start + quint32(std::llround(coursePoint.along / speed)));
            FitFileWriter::putSInt32(values, FitFileWriter::semicircles(waypoint.point.lat));
            FitFileWriter::putSInt32(values, FitFileWriter::semicircles(waypoint.point.lon));
            FitFileWriter::putUInt32(values, quint32(std::llround(coursePoint.along * 100.0)));
            FitFileWriter::putUInt8(values, coursePointType(waypoint.symbol));
            FitFileWriter::putString(values, waypoint.name, CoursePointNameSize);
            writer.data(LocalCoursePoint, values);
        }
    }

    course.fit = writer.file();
    course.name = name;
    course.sport = sport;
    course.points = kept.size();
    course.originalPoints = points.size();
    course.coursePoints = coursePoints.size();
    course.distanceM = total;
    course.ascentM = hasElevation ? int(std::round(ascent)) : -1;
    course.descentM = hasElevation ? int(std::round(descent)) : -1;
    return true;
}
