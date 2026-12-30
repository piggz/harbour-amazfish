#ifndef ZEPPOSHTTPSERVICE_H
#define ZEPPOSHTTPSERVICE_H

#include "abstractzepposservice.h"
#include "huami/zepposdevice.h"

#include <QDateTime>
#include <QUrl>

// The watch sends HTTP requests (for example for the weather) through the phone.
class ZeppOsHttpService : public AbstractZeppOsService {
public:
    static const uint8_t CMD_SIMPLE_REQUEST = 0x01;
    static const uint8_t CMD_SIMPLE_RESPONSE = 0x02;
    static const uint8_t CMD_RAW_DOWNLOAD_REQUEST = 0x03;

    static const uint8_t RESPONSE_SUCCESS = 0x01;
    static const uint8_t RESPONSE_NO_INTERNET = 0x02;

    ZeppOsHttpService(ZeppOSDevice* device);

    QString name() const override;
    void handlePayload(const QByteArray& payload) override;

private:
    void handleUrlRequest(uint8_t requestId, const QString &method, const QUrl &url);
    void handleWeatherRequest(uint8_t requestId, const QUrl &url);
    void replyNoInternet(uint8_t requestId);
    void replyHttpSuccess(uint8_t requestId, int status, const QByteArray &content);

    ZeppOSDevice *m_zeppOsDevice = nullptr;
    QDateTime m_lastWeatherRefresh;
};

#endif // ZEPPOSHTTPSERVICE_H
