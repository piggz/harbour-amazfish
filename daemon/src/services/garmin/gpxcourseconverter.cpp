#include "gpxcourseconverter.h"
#include "fitfilewriter.h"

#include <QStringList>
#include <QVector>
#include <QXmlStreamReader>
#include <QtMath>
#include <cmath>

namespace {

const int MaxFileSize = 20 * 1024 * 1024;
const int MaxPoints = 100000;
// Bytes of the course name field, with its terminating zero.
const int MaxNameSize = 48;
// Elevation changes smaller than this are noise, not climbing.
const double AscentThreshold = 3.0;

// FIT messages, fields and values, see the profile in the FIT SDK.
const quint16 MesgFileId = 0;
const quint16 MesgLap = 19;
const quint16 MesgRecord = 20;
const quint16 MesgEvent = 21;
const quint16 MesgCourse = 31;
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
    LocalRecord
};

struct Point {
    double lat;
    double lon;
    double ele; // NaN when the point has none
};

// Distance on the WGS84 ellipsoid with its radii of curvature at the middle latitude of
// the segment. For the short segments of a course this is the geodesic distance; a sphere
// would come out 0.3 % short in Finland.
double distance(const Point &a, const Point &b)
{
    const double semiMajor = 6378137.0;
    const double flattening = 1 / 298.257223563;
    const double e2 = flattening * (2 - flattening);
    const double lat = qDegreesToRadians((a.lat + b.lat) / 2);
    const double sinLat = std::sin(lat);
    const double w = std::sqrt(1 - e2 * sinLat * sinLat);
    const double meridian = semiMajor * (1 - e2) / (w * w * w);
    const double primeVertical = semiMajor / w;
    double dLon = b.lon - a.lon;
    if (dLon > 180.0)
        dLon -= 360.0;
    else if (dLon < -180.0)
        dLon += 360.0;
    const double north = meridian * qDegreesToRadians(b.lat - a.lat);
    const double east = primeVertical * std::cos(lat) * qDegreesToRadians(dLon);
    return std::hypot(north, east);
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
    for (int i = 0; i < points.size(); ++i) {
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

    course.fit = writer.file();
    course.name = name;
    course.sport = sport;
    course.points = points.size();
    course.distanceM = total;
    course.ascentM = hasElevation ? int(std::round(ascent)) : -1;
    course.descentM = hasElevation ? int(std::round(descent)) : -1;
    return true;
}
