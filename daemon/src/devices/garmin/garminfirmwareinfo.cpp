#include "garminfirmwareinfo.h"
#include "services/garmin/garminfileupload.h"
#include "services/garmin/garmintypes.h"
#include "services/garmin/gpxcourseconverter.h"

#include <QDateTime>
#include <QDebug>
#include <QFileInfo>
#include <QLocale>
#include <QVector>

namespace {

// FIT values read here, see the profile in the FIT SDK.
const quint8 FitFileTypeCourse = 6;
const quint16 FitMesgFileId = 0;
const quint16 FitMesgLap = 19;
const quint8 FitFieldFileIdType = 0;
const quint8 FitFieldLapTotalDistance = 9; // uint32, in centimetres

struct FitFieldDef {
    quint8 num = 0;
    quint8 size = 0;
};

// What a definition message says about the data messages of its local type.
struct FitLocalDef {
    bool valid = false;
    bool bigEndian = false;
    quint16 global = 0;
    QVector<FitFieldDef> fields;
    int developerSize = 0;
};

struct FitSummary {
    int fileType = -1;
    qint64 distanceCm = -1;
};

quint32 readUInt(const QByteArray &bytes, int pos, int size, bool bigEndian)
{
    quint32 value = 0;
    for (int i = 0; i < size; ++i)
        value = (value << 8) | quint8(bytes.at(pos + (bigEndian ? i : size - 1 - i)));
    return value;
}

// Checks the FIT header and both CRCs, then walks the records far enough to find the
// file type (file_id, which must be the first message) and the distance of a course
// (its lap). false for anything that is not one well formed FIT file.
bool readFit(const QByteArray &bytes, FitSummary &summary)
{
    if (bytes.size() < 14)
        return false;
    const int headerSize = quint8(bytes.at(0));
    if (headerSize < 12 || bytes.mid(8, 4) != ".FIT")
        return false;
    const quint32 dataSize = readUInt(bytes, 4, 4, false);
    // One file only, chained FIT files are not sent.
    if (qint64(headerSize) + dataSize + 2 != bytes.size())
        return false;
    const int end = headerSize + int(dataSize);
    if (computeCrc16(bytes.left(end)) != readUInt(bytes, end, 2, false))
        return false;
    if (headerSize >= 14) {
        // 0 means the header CRC was not written.
        const quint16 headerCrc = quint16(readUInt(bytes, 12, 2, false));
        if (headerCrc != 0 && computeCrc16(bytes.left(12)) != headerCrc)
            return false;
    }

    FitLocalDef defs[16];
    bool firstData = true;
    int pos = headerSize;
    while (pos < end) {
        const quint8 header = quint8(bytes.at(pos++));
        int local;
        if (header & 0x80) {
            // Compressed timestamp header: a data message, local type in bits 5 and 6.
            local = (header >> 5) & 0x03;
        } else if (header & 0x40) {
            // Definition message: reserved, architecture, global number, field count, fields.
            FitLocalDef &def = defs[header & 0x0F];
            if (pos + 5 > end)
                return false;
            def.valid = true;
            def.bigEndian = bytes.at(pos + 1) != 0;
            def.global = quint16(readUInt(bytes, pos + 2, 2, def.bigEndian));
            const int count = quint8(bytes.at(pos + 4));
            pos += 5;
            if (pos + 3 * count > end)
                return false;
            def.fields.clear();
            for (int i = 0; i < count; ++i, pos += 3) {
                FitFieldDef field;
                field.num = quint8(bytes.at(pos));
                field.size = quint8(bytes.at(pos + 1));
                def.fields.append(field);
            }
            def.developerSize = 0;
            if (header & 0x20) {
                if (pos + 1 > end)
                    return false;
                const int developerCount = quint8(bytes.at(pos++));
                if (pos + 3 * developerCount > end)
                    return false;
                for (int i = 0; i < developerCount; ++i, pos += 3)
                    def.developerSize += quint8(bytes.at(pos + 1));
            }
            continue;
        } else {
            local = header & 0x0F;
        }

        const FitLocalDef &def = defs[local];
        if (!def.valid || (firstData && def.global != FitMesgFileId))
            return false;
        firstData = false;
        for (const FitFieldDef &field : def.fields) {
            if (pos + field.size > end)
                return false;
            if (def.global == FitMesgFileId && field.num == FitFieldFileIdType && field.size == 1) {
                summary.fileType = quint8(bytes.at(pos));
            } else if (def.global == FitMesgLap && field.num == FitFieldLapTotalDistance && field.size == 4
                       && summary.distanceCm < 0) {
                const quint32 cm = readUInt(bytes, pos, 4, def.bigEndian);
                if (cm != 0xFFFFFFFF) // FIT's invalid value
                    summary.distanceCm = cm;
            }
            pos += field.size;
        }
        if (pos + def.developerSize > end)
            return false;
        pos += def.developerSize;
        // Only a course is installed, so another file type needs no more reading.
        if (summary.fileType >= 0 && summary.fileType != FitFileTypeCourse)
            return true;
    }
    return summary.fileType >= 0;
}

} // namespace

GarminFirmwareInfo::GarminFirmwareInfo(const QByteArray &bytes, const QString &path)
{
    m_bytes = bytes;
    m_fileName = path;
    m_type = Invalid;
    // A .prg starts with its header section, magic d0 00 d0 0d.
    static const QByteArray prgMagic = QByteArray::fromHex("d000d0");
    FitSummary fit;
    if (m_bytes.startsWith(prgMagic)) {
        m_type = ConnectIQApp;
        // Short: the page shows the file name above, and a long line is cut off.
        m_version = QObject::tr("Connect IQ app (%1 kB)").arg((m_bytes.size() + 1023) / 1024);
    } else if (readFit(m_bytes, fit) && fit.fileType == FitFileTypeCourse) {
        m_type = GarminCourse;
        if (fit.distanceCm >= 0)
            m_version = QObject::tr("Course (%1 km)").arg(QLocale().toString(fit.distanceCm / 100000.0, 'f', 1));
        else
            m_version = QObject::tr("Course (%1 kB)").arg((m_bytes.size() + 1023) / 1024);
    } else if (GpxCourseConverter::looksLikeGpx(m_bytes)) {
        // The watch takes courses in FIT only, so the GPX is converted here and the FIT
        // is what bytes() gives to send.
        GpxCourseConverter::Course course;
        QString error;
        if (GpxCourseConverter::convert(m_bytes, QFileInfo(path).completeBaseName(),
                                        QDateTime::currentMSecsSinceEpoch() / 1000, course, &error)) {
            m_bytes = course.fit;
            m_type = GarminCourse;
            m_version = QObject::tr("Course (%1 km)").arg(QLocale().toString(course.distanceM / 1000.0, 'f', 1));
            qDebug() << Q_FUNC_INFO << "GPX to course:" << course.points << "of" << course.originalPoints << "points," << course.coursePoints << "course points, sport" << course.sport
                     << "ascent" << course.ascentM << "descent" << course.descentM;
        } else {
            qWarning() << Q_FUNC_INFO << "GPX not converted:" << error;
        }
    }
    qDebug() << Q_FUNC_INFO << m_type << m_bytes.size();
}

bool GarminFirmwareInfo::supportedOnDevice(const QString &device) const
{
    // A .prg is built for one watch model, but the file does not name the model the way the
    // paired name does, so the model is not checked here. A course fits any model.
    Q_UNUSED(device);
    return m_type == ConnectIQApp || m_type == GarminCourse;
}

quint8 GarminFirmwareInfo::fileType() const
{
    if (m_type == GarminCourse)
        return GarminFileUpload::FileTypeFit;
    return GarminFileUpload::FileTypePrg;
}

quint8 GarminFirmwareInfo::fileSubType() const
{
    if (m_type == GarminCourse)
        return GarminFileUpload::SubTypeCourse;
    return GarminFileUpload::SubTypePrg;
}
