#ifndef GARMINFILEUPLOAD_H
#define GARMINFILEUPLOAD_H

#include <QObject>
#include <QByteArray>
#include <QString>

class CommunicatorV2;
class QTimer;

// Sends a file to the watch with the GFDI file transfer, for example a Connect IQ app (.prg):
// CreateFile asks the watch for a file index, UploadRequest opens the file for writing and
// FileTransferData sends the data in parts. The watch acknowledges each step with a status,
// and the next step is sent only then. One file at a time.
class GarminFileUpload : public QObject
{
    Q_OBJECT
public:
    explicit GarminFileUpload(CommunicatorV2 *communicator);

    // A Connect IQ app (.prg) is file type 255, sub type 17.
    static constexpr quint8 FileTypePrg = 255;
    static constexpr quint8 SubTypePrg = 17;
    // A FIT file is type 128, its sub type is the FIT file type: 6 is a course.
    static constexpr quint8 FileTypeFit = 128;
    static constexpr quint8 SubTypeCourse = 6;

    // false when a file is already being sent or the data is empty.
    bool start(const QByteArray &data, quint8 fileType, quint8 subType);
    bool running() const { return mRunning; }
    // The connection was lost: the file is not sent.
    void cancel();
    // The largest GFDI message the watch accepts (DeviceInformation).
    void setMaxPacketSize(int size);

    // The watch's status for CreateFile, UploadRequest and FileTransferData:
    // [original message id][status][...].
    void onCreateFileStatus(const QByteArray &status);
    void onUploadRequestStatus(const QByteArray &status);
    void onFileTransferDataStatus(const QByteArray &status);

signals:
    void progress(int percent);
    // ok false: reason tells what the watch or the transfer said.
    void finished(bool ok, const QString &reason);

private:
    void sendNextPart();
    void fail(const QString &reason);
    void restartTimeout();

    CommunicatorV2 *mCommunicator = nullptr;
    QTimer *mTimeout = nullptr;
    QByteArray mData;
    quint8 mFileType = 0;
    quint8 mSubType = 0;
    quint16 mFileIndex = 0;
    int mSent = 0;        // bytes sent and acknowledged up to the part being sent
    int mPartEnd = 0;     // end of the part waiting for its status
    quint16 mCrc = 0;     // CRC of the data up to mSent
    bool mRunning = false;
    int mMaxPacketSize = 375; // as Gadgetbridge, until the watch tells its own
    int mLastPercent = -1;
};

#endif // GARMINFILEUPLOAD_H
