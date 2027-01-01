#include "banglefirmwareinfo.h"

#include <QDebug>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtEndian>
#include <zlib.h>

// As the Firmware Update app (apps/fwupdate/custom.html of BangleApps)
static const quint32 AppStart = 0x26000;
static const quint32 AppMaxLength = 0xda000;
static const quint32 HeaderVersion = 0x12345678;

static quint32 read32(const QByteArray& data, int offset)
{
    return qFromLittleEndian<quint32>(reinterpret_cast<const uchar*>(data.constData() + offset));
}

static quint16 read16(const QByteArray& data, int offset)
{
    return qFromLittleEndian<quint16>(reinterpret_cast<const uchar*>(data.constData() + offset));
}

static QByteArray inflateRaw(const QByteArray& compressed, int size)
{
    QByteArray out(size, Qt::Uninitialized);
    z_stream stream = {};
    // negative window bits: deflate data without a zlib header, as in a zip
    if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) {
        return QByteArray();
    }
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(compressed.constData()));
    stream.avail_in = compressed.size();
    stream.next_out = reinterpret_cast<Bytef*>(out.data());
    stream.avail_out = out.size();
    int result = inflate(&stream, Z_FINISH);
    inflateEnd(&stream);
    if (result != Z_STREAM_END || int(stream.total_out) != size) {
        return QByteArray();
    }
    return out;
}

// The central directory at the end of the archive lists the files with their sizes, also when the local headers
// leave them out
QMap<QString, QByteArray> BangleFirmwareInfo::unzip(const QByteArray& zip)
{
    QMap<QString, QByteArray> files;
    int end = zip.size() - 22;
    // the end record is followed by a comment of at most 64 KiB
    while (end >= 0 && end >= zip.size() - 22 - 0xffff && read32(zip, end) != 0x06054b50) {
        end--;
    }
    if (end < 0 || read32(zip, end) != 0x06054b50) {
        return files;
    }
    int count = read16(zip, end + 10);
    int entry = read32(zip, end + 16);
    for (int i = 0; i < count; i++) {
        if (entry + 46 > zip.size() || read32(zip, entry) != 0x02014b50) {
            return {};
        }
        int method = read16(zip, entry + 10);
        int compressedSize = read32(zip, entry + 20);
        int size = read32(zip, entry + 24);
        int nameLength = read16(zip, entry + 28);
        int extraLength = read16(zip, entry + 30);
        int commentLength = read16(zip, entry + 32);
        int local = read32(zip, entry + 42);
        QString name = QString::fromUtf8(zip.mid(entry + 46, nameLength));
        entry += 46 + nameLength + extraLength + commentLength;

        if (local + 30 > zip.size() || read32(zip, local) != 0x04034b50) {
            return {};
        }
        int dataStart = local + 30 + read16(zip, local + 26) + read16(zip, local + 28);
        if (dataStart + compressedSize > zip.size()) {
            return {};
        }
        QByteArray data = zip.mid(dataStart, compressedSize);
        if (method == 8) {
            data = inflateRaw(data, size);
        } else if (method != 0) {
            return {};
        }
        if (data.size() != size) {
            return {};
        }
        files.insert(name, data);
    }
    return files;
}

BangleFirmwareInfo::BangleFirmwareInfo(const QByteArray& bytes, const QString& path)
{
    m_bytes = bytes;
    m_fileName = path;
    m_type = Invalid;

    QMap<QString, QByteArray> files = unzip(bytes);
    // some downloads hold the package zipped once more
    if (files.size() == 1 && files.firstKey().endsWith(".zip")) {
        files = unzip(files.first());
    }
    QJsonObject application = QJsonDocument::fromJson(files.value("manifest.json"))
                                  .object()
                                  .value("manifest")
                                  .toObject()
                                  .value("application")
                                  .toObject();
    QByteArray app = files.value(application.value("bin_file").toString());
    if (app.isEmpty() || quint32(app.size()) > AppMaxLength) {
        qWarning() << Q_FUNC_INFO << "no Bangle.js application in" << path << files.keys() << app.size();
        return;
    }

    // typedef struct { uint32_t address; uint32_t size; uint32_t CRC; uint32_t version; } FlashHeader;
    QByteArray header(16, '\0');
    uchar* h = reinterpret_cast<uchar*>(header.data());
    qToLittleEndian<quint32>(AppStart, h);
    qToLittleEndian<quint32>(app.size(), h + 4);
    qToLittleEndian<quint32>(crc32(0, reinterpret_cast<const Bytef*>(app.constData()), app.size()), h + 8);
    qToLittleEndian<quint32>(HeaderVersion, h + 12);
    m_storageContents = header + app;

    m_type = Firmware;
    m_version = QObject::tr("Firmware %1").arg(QFileInfo(path).completeBaseName());
    qDebug() << Q_FUNC_INFO << m_version << app.size() << "bytes";
}

bool BangleFirmwareInfo::supportedOnDevice(const QString& device) const
{
    Q_UNUSED(device);
    return m_type == Firmware;
}

QByteArray BangleFirmwareInfo::storageContents() const
{
    return m_storageContents;
}
