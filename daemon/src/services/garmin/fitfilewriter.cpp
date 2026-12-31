#include "fitfilewriter.h"
#include "garmintypes.h"

#include <QtGlobal>
#include <cmath>
#include <limits>

void FitFileWriter::define(quint8 local, quint16 global, const QVector<Field> &fields)
{
    Q_ASSERT(local < 16);
    mRecords.append(char(0x40 | (local & 0x0F))); // definition message header
    mRecords.append(char(0)); // reserved
    mRecords.append(char(0)); // architecture: little endian
    putUInt16(mRecords, global);
    mRecords.append(char(fields.size()));
    int size = 0;
    for (const Field &field : fields) {
        mRecords.append(char(field.number));
        mRecords.append(char(field.size));
        mRecords.append(char(field.baseType));
        size += field.size;
    }
    mDataSize[local & 0x0F] = size;
}

bool FitFileWriter::data(quint8 local, const QByteArray &values)
{
    if (local >= 16 || mDataSize[local] != values.size()) {
        Q_ASSERT_X(false, "FitFileWriter::data", "the values do not match the definition");
        return false;
    }
    mRecords.append(char(local)); // data message header
    mRecords.append(values);
    return true;
}

QByteArray FitFileWriter::file() const
{
    QByteArray out;
    out.append(char(14)); // header size
    out.append(char(0x10)); // protocol version 1.0: nothing of 2.0 is used
    putUInt16(out, 2100); // profile version 21.00
    putUInt32(out, quint32(mRecords.size()));
    out.append(".FIT", 4);
    putUInt16(out, computeCrc16(out));
    out.append(mRecords);
    putUInt16(out, computeCrc16(out));
    return out;
}

void FitFileWriter::putUInt8(QByteArray &out, quint8 value)
{
    out.append(char(value));
}

void FitFileWriter::putUInt16(QByteArray &out, quint16 value)
{
    out.append(char(value & 0xFF));
    out.append(char((value >> 8) & 0xFF));
}

void FitFileWriter::putUInt32(QByteArray &out, quint32 value)
{
    for (int i = 0; i < 4; ++i)
        out.append(char((value >> (8 * i)) & 0xFF));
}

void FitFileWriter::putSInt32(QByteArray &out, qint32 value)
{
    putUInt32(out, quint32(value));
}

void FitFileWriter::putString(QByteArray &out, const QString &value, int size)
{
    if (size <= 0)
        return;
    QByteArray utf8 = value.toUtf8();
    if (utf8.size() > size - 1) {
        utf8.truncate(size - 1);
        // Do not leave half of a multibyte character: find where the last one starts
        // and drop it if its bytes did not all fit.
        int start = utf8.size() - 1;
        while (start > 0 && (quint8(utf8.at(start)) & 0xC0) == 0x80)
            --start;
        if (start >= 0) {
            const quint8 lead = quint8(utf8.at(start));
            const int length = lead < 0x80 ? 1 : lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : 2;
            if (start + length > utf8.size())
                utf8.truncate(start);
        }
    }
    out.append(utf8);
    out.append(QByteArray(size - utf8.size(), '\0'));
}

qint32 FitFileWriter::semicircles(double degrees)
{
    const double value = std::round(degrees * (2147483648.0 / 180.0));
    if (value >= double(std::numeric_limits<qint32>::max()))
        return std::numeric_limits<qint32>::max();
    if (value <= double(std::numeric_limits<qint32>::min()))
        return std::numeric_limits<qint32>::min();
    return qint32(value);
}
