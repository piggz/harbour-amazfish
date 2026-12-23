#include "garminfileupload.h"
#include "communicator_v2.h"
#include "garmintypes.h"
#include "garmingfdimessage.h"

#include <QDebug>
#include <QTimer>

#include <random>

namespace {
// GFDI envelope (length, id, CRC) 6 bytes + FileTransferData header (flags, CRC, offset) 7 bytes.
constexpr int FileTransferDataOverhead = 13;
// The watch answers each step in a moment; without an answer the transfer is given up.
constexpr int StatusTimeoutMs = 20000;
constexpr quint8 StatusAck = 0;

QString createStatusName(quint8 s)
{
    switch (s) {
    case 0: return QStringLiteral("OK");
    case 1: return QStringLiteral("DUPLICATE");
    case 2: return QStringLiteral("NO_SPACE");
    case 3: return QStringLiteral("UNSUPPORTED");
    case 4: return QStringLiteral("NO_SLOTS");
    case 5: return QStringLiteral("NO_SPACE_FOR_TYPE");
    default: return QStringLiteral("UNKNOWN %1").arg(s);
    }
}

QString uploadStatusName(quint8 s)
{
    switch (s) {
    case 0: return QStringLiteral("OK");
    case 1: return QStringLiteral("INDEX_UNKNOWN");
    case 2: return QStringLiteral("INDEX_NOT_WRITEABLE");
    case 3: return QStringLiteral("NO_SPACE_LEFT");
    case 4: return QStringLiteral("INVALID");
    case 5: return QStringLiteral("NOT_READY");
    case 6: return QStringLiteral("CRC_INCORRECT");
    default: return QStringLiteral("UNKNOWN %1").arg(s);
    }
}

QString transferStatusName(quint8 s)
{
    switch (s) {
    case 0: return QStringLiteral("OK");
    case 1: return QStringLiteral("RESEND");
    case 2: return QStringLiteral("ABORT");
    case 3: return QStringLiteral("CRC_MISMATCH");
    case 4: return QStringLiteral("OFFSET_MISMATCH");
    case 5: return QStringLiteral("SYNC_PAUSED");
    default: return QStringLiteral("UNKNOWN %1").arg(s);
    }
}
}

GarminFileUpload::GarminFileUpload(CommunicatorV2 *communicator)
    : QObject(communicator), mCommunicator(communicator)
{
    mTimeout = new QTimer(this);
    mTimeout->setSingleShot(true);
    connect(mTimeout, &QTimer::timeout, this, [this]() {
        fail(QStringLiteral("no answer from the watch"));
    });
}

void GarminFileUpload::setMaxPacketSize(int size)
{
    // A part must carry some data after the headers.
    if (size > FileTransferDataOverhead + 16)
        mMaxPacketSize = size;
}

bool GarminFileUpload::start(const QByteArray &data, quint8 fileType, quint8 subType)
{
    if (mRunning || data.isEmpty() || !mCommunicator)
        return false;

    mData = data;
    mFileType = fileType;
    mSubType = subType;
    mFileIndex = 0;
    mSent = 0;
    mPartEnd = 0;
    mCrc = 0;
    mLastPercent = -1;
    mRunning = true;

    // [size][file type][sub type][file index 0 = the watch picks][reserved][sub type mask]
    // [number mask][path length 0][random file id]
    QByteArray payload;
    writeU32le(payload, quint32(mData.size()));
    payload.append(char(mFileType));
    payload.append(char(mSubType));
    writeU16le(payload, 0);
    payload.append(char(0));
    payload.append(char(0));
    writeU16le(payload, 0xFFFF);
    writeU16le(payload, 0);
    // A new file id each time (std::random_device: Qt 5.6 has no QRandomGenerator, Qt 6 no qrand).
    static std::mt19937_64 rng{std::random_device{}()};
    const quint64 fileId = rng();
    writeU64le(payload, fileId);

    qInfo() << Q_FUNC_INFO << "Garmin: sending a file of" << mData.size() << "bytes, type"
            << mFileType << "/" << mSubType;
    emit progress(0);
    restartTimeout();
    mCommunicator->sendMessage("CREATE FILE", wrapInGfdiEnvelope(MessageId::CreateFile, payload));
    return true;
}

void GarminFileUpload::cancel()
{
    if (mRunning)
        fail(QStringLiteral("disconnected"));
}

void GarminFileUpload::onCreateFileStatus(const QByteArray &status)
{
    if (!mRunning) {
        qDebug() << Q_FUNC_INFO << "Garmin: CreateFile status without an upload";
        return;
    }
    // [id][status][create status][file index][file type][sub type][file number]
    if (status.size() < 6) {
        fail(QStringLiteral("short CreateFile status"));
        return;
    }
    const quint8 s = u8le(status, 2);
    const quint8 createStatus = u8le(status, 3);
    if (s != StatusAck || createStatus != 0) {
        fail(QStringLiteral("CreateFile: status %1, %2").arg(s).arg(createStatusName(createStatus)));
        return;
    }
    mFileIndex = u16le(status, 4);
    qInfo() << Q_FUNC_INFO << "Garmin: the watch created file index" << mFileIndex;

    // [file index][size][offset][CRC seed]
    QByteArray payload;
    writeU16le(payload, mFileIndex);
    writeU32le(payload, quint32(mData.size()));
    writeU32le(payload, 0);
    writeU16le(payload, 0);
    restartTimeout();
    mCommunicator->sendMessage("UPLOAD REQUEST", wrapInGfdiEnvelope(MessageId::UploadRequest, payload));
}

void GarminFileUpload::onUploadRequestStatus(const QByteArray &status)
{
    if (!mRunning) {
        qDebug() << Q_FUNC_INFO << "Garmin: UploadRequest status without an upload";
        return;
    }
    // [id][status][upload status][data offset][max file size][CRC seed]
    if (status.size() < 8) {
        fail(QStringLiteral("short UploadRequest status"));
        return;
    }
    const quint8 s = u8le(status, 2);
    const quint8 uploadStatus = u8le(status, 3);
    if (s != StatusAck || uploadStatus != 0) {
        fail(QStringLiteral("UploadRequest: status %1, %2").arg(s).arg(uploadStatusName(uploadStatus)));
        return;
    }
    const quint32 offset = u32le(status, 4);
    if (offset != 0) {
        fail(QStringLiteral("UploadRequest: the watch wants offset %1").arg(offset));
        return;
    }
    sendNextPart();
}

void GarminFileUpload::onFileTransferDataStatus(const QByteArray &status)
{
    if (!mRunning) {
        qDebug() << Q_FUNC_INFO << "Garmin: FileTransferData status without an upload";
        return;
    }
    // [id][status][transfer status][data offset]
    const quint8 s = status.size() > 2 ? u8le(status, 2) : 0xFF;
    const quint8 transferStatus = status.size() > 3 ? u8le(status, 3) : 0xFF;
    if (s != StatusAck || transferStatus != 0 || status.size() < 8) {
        fail(QStringLiteral("FileTransferData: status %1, %2").arg(s).arg(transferStatusName(transferStatus)));
        return;
    }
    const int offset = int(u32le(status, 4));
    if (offset != mPartEnd) {
        fail(QStringLiteral("FileTransferData: the watch is at %1, sent up to %2").arg(offset).arg(mPartEnd));
        return;
    }
    mCrc = computeCrc16(mData.mid(mSent, mPartEnd - mSent), mCrc);
    mSent = mPartEnd;

    const int percent = int(qint64(mSent) * 100 / mData.size());
    if (percent != mLastPercent) {
        mLastPercent = percent;
        emit progress(percent);
    }

    if (mSent >= mData.size()) {
        mTimeout->stop();
        mRunning = false;
        mData.clear();
        qInfo() << Q_FUNC_INFO << "Garmin: file sent, file index" << mFileIndex;
        // As Gadgetbridge: tells the watch that the transfer is complete.
        mCommunicator->sendMessage("SYNC COMPLETE", GfdiMessageGenerator::systemEvent(0, 0));
        emit finished(true, QString());
        return;
    }
    sendNextPart();
}

void GarminFileUpload::sendNextPart()
{
    const int partSize = qMin(mData.size() - mSent, mMaxPacketSize - FileTransferDataOverhead);
    const QByteArray part = mData.mid(mSent, partSize);
    mPartEnd = mSent + part.size();

    // [flags][CRC of the data up to the end of this part][offset][part]
    QByteArray payload;
    payload.append(char(0));
    writeU16le(payload, computeCrc16(part, mCrc));
    writeU32le(payload, quint32(mSent));
    payload.append(part);
    restartTimeout();
    mCommunicator->sendMessage("FILE TRANSFER DATA", wrapInGfdiEnvelope(MessageId::FileTransferData, payload));
}

void GarminFileUpload::fail(const QString &reason)
{
    qWarning() << Q_FUNC_INFO << "Garmin: file upload failed:" << reason << "at" << mSent << "of" << mData.size();
    mTimeout->stop();
    const bool wasRunning = mRunning;
    mRunning = false;
    mData.clear();
    if (wasRunning)
        emit finished(false, reason);
}

void GarminFileUpload::restartTimeout()
{
    mTimeout->start(StatusTimeoutMs);
}
