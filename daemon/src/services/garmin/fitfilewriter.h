#ifndef FITFILEWRITER_H
#define FITFILEWRITER_H

#include <QByteArray>
#include <QString>
#include <QVector>

// Writes a FIT file: a 14 byte header, definition and data messages, and the CRC at the
// end, all little endian. Only what Amazfish needs: no developer fields and no
// compressed timestamp headers. The format is described in the FIT SDK.
class FitFileWriter
{
public:
    // FIT base types, the third byte of a field definition.
    enum BaseType : quint8 {
        Enum = 0x00,
        UInt8 = 0x02,
        String = 0x07,
        UInt16 = 0x84,
        SInt32 = 0x85,
        UInt32 = 0x86,
        UInt32z = 0x8C
    };

    struct Field {
        quint8 number;
        quint8 size;
        quint8 baseType;
    };

    // Seconds between the Unix epoch and the FIT epoch (1989-12-31 00:00 UTC).
    static constexpr qint64 FitEpochOffset = 631065600;

    // Defines local message type local (0 to 15) as global message global. The data
    // messages of that type then hold these fields in this order.
    void define(quint8 local, quint16 global, const QVector<Field> &fields);
    // Adds a data message. values holds the fields of the definition in order, written
    // with the put functions below. false when the size does not match the definition.
    bool data(quint8 local, const QByteArray &values);
    // The whole file.
    QByteArray file() const;

    static void putUInt8(QByteArray &out, quint8 value);
    static void putUInt16(QByteArray &out, quint16 value);
    static void putUInt32(QByteArray &out, quint32 value);
    static void putSInt32(QByteArray &out, qint32 value);
    // UTF-8, cut on a character boundary and padded with zeros to size bytes, always
    // with at least one terminating zero.
    static void putString(QByteArray &out, const QString &value, int size);

    // Degrees to FIT semicircles.
    static qint32 semicircles(double degrees);

private:
    QByteArray mRecords;
    int mDataSize[16] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
};

#endif // FITFILEWRITER_H
