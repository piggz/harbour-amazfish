#ifndef ZEPPOSHTTPSERVICE_H
#define ZEPPOSHTTPSERVICE_H

#include "abstractzepposservice.h"

class ZeppOsHttpService : public AbstractZeppOsService {
public:
    static const uint8_t CMD_SIMPLE_REQUEST = 0x01;
    static const uint8_t CMD_SIMPLE_RESPONSE = 0x02;
    static const uint8_t CMD_RAW_DOWNLOAD_REQUEST = 0x03;
    static const uint8_t CMD_RAW_DOWNLOAD_START = 0x04;
    static const uint8_t CMD_RAW_DOWNLOAD_FINISH = 0x05;

    static const uint8_t RESPONSE_SUCCESS = 0x01;
    static const uint8_t RESPONSE_NO_INTERNET = 0x02;

    class Callback {
        virtual void onFileDownloadFinish(bool success) = 0;
        virtual void onFileDownloadProgress(int progress) = 0;
    };

    ZeppOsHttpService(ZeppOSDevice *device);

    void handlePayload(const QByteArray &payload) override;
    QString name() const override;

    void registerForDownload(const QString& url, QUrl uri, Callback *callback);

private:
    /**
     * A map from url to local file URI that will be served to the watch.
     */
    QMap<QString, QUrl> urlToLocalFile;
    QMap<QString, Callback*> urlDownloadCallbacks;

    void handleUrlRequest(int requestId, const QString& method, const QString& urlString);
    void handleRawDownloadRequest(int requestId, const QString&  urlString);
    void onRawDownloadFinish(int requestId, bool success);
    void replyHttpNoInternet(int requestId);
    void replySimpleHttpSuccess(int requestId, int status, const QString& content);
    void replySimpleHttpSuccess(int requestId, int status, const QByteArray& contentBytes);

};

#endif // ZEPPOSHTTPSERVICE_H
