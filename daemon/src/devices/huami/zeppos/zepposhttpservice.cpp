#include "zepposhttpservice.h"

#include "weather/currentweather.h"
#include "zepposweatherhandler.h"

#include <QDebug>
#include <QUrlQuery>

ZeppOsHttpService::ZeppOsHttpService(ZeppOSDevice* device)
    : AbstractZeppOsService(device, true)
    , m_zeppOsDevice(device)
{
    m_endpoint = 0x0001;
}

QString ZeppOsHttpService::name() const
{
    return "Http";
}

void ZeppOsHttpService::handlePayload(const QByteArray& payload)
{
    if (payload.size() < 2) {
        qDebug() << "HTTP payload is too short:" << payload.toHex();
        return;
    }

    const uint8_t requestId = payload[1];

    switch (payload[0]) {
    case CMD_SIMPLE_REQUEST: {
        // Layout: 01, request id, method\0, url\0, number of headers, headers...
        int pos = 2;
        const int methodEnd = payload.indexOf('\0', pos);
        if (methodEnd < 0) {
            qDebug() << "Failed to decode HTTP method";
            replyNoInternet(requestId);
            return;
        }
        const QString method = QString::fromUtf8(payload.mid(pos, methodEnd - pos));
        pos = methodEnd + 1;

        const int urlEnd = payload.indexOf('\0', pos);
        if (urlEnd < 0) {
            qDebug() << "Failed to decode HTTP url";
            replyNoInternet(requestId);
            return;
        }
        const QUrl url(QString::fromUtf8(payload.mid(pos, urlEnd - pos)));

        // The headers after the url contain an account token: never parse or log them
        handleUrlRequest(requestId, method, url);
        return;
    }
    case CMD_RAW_DOWNLOAD_REQUEST:
        // Format unknown, keep the previous behaviour
        replyNoInternet(requestId);
        return;
    }

    qDebug() << "Unexpected HTTP payload byte" << payload.toHex();
}

void ZeppOsHttpService::handleUrlRequest(uint8_t requestId, const QString &method, const QUrl &url)
{
    // Log only the path: the query contains the location
    qDebug() << Q_FUNC_INFO << method << url.path() << requestId;

    if (method == "GET" && url.path().startsWith("/weather/")) {
        handleWeatherRequest(requestId, url);
        return;
    }

    replyNoInternet(requestId);
}

void ZeppOsHttpService::handleWeatherRequest(uint8_t requestId, const QUrl &url)
{
    const CurrentWeather *weather = m_zeppOsDevice->weather();

    if (!weather || weather->dateTime() == 0) {
        // No data yet: ask for a fetch, but not more than once a minute,
        // because the watch sends several requests in a row
        const QDateTime now = QDateTime::currentDateTime();
        if (!m_lastWeatherRefresh.isValid() || m_lastWeatherRefresh.secsTo(now) >= 60) {
            m_lastWeatherRefresh = now;
            emit m_zeppOsDevice->weatherRequested();
        }
    }

    const ZeppOsWeatherHandler::Response response =
            ZeppOsWeatherHandler::handleHttpRequest(url.path(), QUrlQuery(url), weather);

    // For debugging, the body holds no personal data: qDebug() << response.body;
    replyHttpSuccess(requestId, response.httpStatus, response.body);
}

void ZeppOsHttpService::replyNoInternet(uint8_t requestId)
{
    qDebug() << Q_FUNC_INFO << requestId;

    QByteArray cmd;
    cmd += char(CMD_SIMPLE_RESPONSE);
    cmd += char(requestId);
    cmd += char(RESPONSE_NO_INTERNET);
    cmd += QByteArray(4, 0x00);

    write(cmd);
}

void ZeppOsHttpService::replyHttpSuccess(uint8_t requestId, int status, const QByteArray &content)
{
    qDebug() << Q_FUNC_INFO << requestId << status << content.size();

    QByteArray cmd;
    cmd += char(CMD_SIMPLE_RESPONSE);
    cmd += char(requestId);
    cmd += char(RESPONSE_SUCCESS);
    cmd += static_cast<char>(static_cast<uint8_t>(status)); // a single byte, like Gadgetbridge

    // Body length as little-endian 32-bit integer
    const quint32 length = static_cast<quint32>(content.size());
    for (int i = 0; i < 4; ++i) {
        cmd += static_cast<char>((length >> (8 * i)) & 0xFF);
    }
    cmd += content;

    write(cmd);
}
