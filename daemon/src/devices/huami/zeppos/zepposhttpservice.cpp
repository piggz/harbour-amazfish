#include "zepposhttpservice.h"
#include "typeconversion.h"
#include <QUrl>

ZeppOsHttpService::ZeppOsHttpService(ZeppOSDevice* device)
    : AbstractZeppOsService(device, true)
{
    m_endpoint = 0x0001;
}

void ZeppOsHttpService::handlePayload(const QByteArray& payload)
{
    qDebug() << Q_FUNC_INFO;

    int requestId;
    QString method;
    QString url;
    QString headerKey;
    QString headerValue;
    int numHeaders = 0;
    QMap<QString, QString> headers;

    QByteArray buf(payload);

    switch (payload[0]) {
    case CMD_SIMPLE_REQUEST:
        requestId = payload[1] & 0xff;
        buf = buf.mid(2);
        method = TypeConversion::extractString(buf);
        if (method.isEmpty()) {
            qDebug() << "Failed to decode method from payload";
            replyHttpNoInternet(requestId);
            return;
        }

        buf = buf.mid(method.length() + 1);
        url = TypeConversion::extractString(buf);
        if (url.isEmpty()) {
            qDebug() << "Failed to decode url from payload";
            return;
        }

        // headers after, but we ignore them
        buf = buf.mid(url.length() + 1);
        numHeaders = buf[0] & 0xff;

        for (int i = 0; i < numHeaders; i++) {
            headerKey = TypeConversion::extractString(buf);
            buf = buf.mid(headerKey.length() + 1);

            headerValue = TypeConversion::extractString(buf);
            buf = buf.mid(headerValue.length() + 1);
        }

        qDebug() << "Got simple HTTP request:" << method << url << headers;

        handleUrlRequest(requestId, method, url);
        return;
    case CMD_RAW_DOWNLOAD_REQUEST:
        requestId = payload[1] & 0xff;
        buf = buf.mid(2);
        url = TypeConversion::extractString(buf);
        if (url.isEmpty()) {
            qDebug() << "Failed to decode url from payload";
            return;
        }

        // headers after, but we ignore them
        qDebug() << "Got ray HTTP request:" << url << headers;

        handleRawDownloadRequest(requestId, url);
        return;
    }

    qDebug() << "Unexpected http byte " << (uint8_t)payload[0];
}

QString ZeppOsHttpService::name() const
{
    return "http";
}

void ZeppOsHttpService::registerForDownload(const QString& url, QUrl uri, Callback* callback)
{
    urlToLocalFile[url] = uri;
    urlDownloadCallbacks[url] = callback;
}

void ZeppOsHttpService::handleUrlRequest(int requestId, const QString& method, const QString& urlString)
{
    qDebug() << Q_FUNC_INFO;

#if 0

        final int statusCode;
        final String response;

        if (path.startsWith("/weather/")) {
            if (path.startsWith("/weather/v5/")) {
                statusCode = 200;
                response = ZeppOsWeatherHandlerV5.handleHttpRequest(path, query);
            } else if (weatherHandler != null) {
                final ZeppOsWeatherHandler.Response weatherResponse = weatherHandler.handleHttpRequest(path, query);
                statusCode = weatherResponse.getHttpStatusCode();
                response = weatherResponse.toJson();
            } else {
                LOG.error("Weather handler is null");
                statusCode = 0;
                response = null;
            }
        } else if (host.equals("api-mifit.huami.com") && path.startsWith("/apps/")) {
            statusCode = 200;
            response = HttpAppsSettingsHandler.handleHttpRequest(path, query);
        } else {
            LOG.error("Unhandled simple request URL {}", url);
            statusCode = 0;
            response = null;
        }

        if (response != null) {
            replySimpleHttpSuccess(requestId, statusCode, response);
        } else {
            replyHttpNoInternet(requestId);
        }
#endif
    if (!(method == "GET")) {
        qDebug() << "Unable to handle HTTP method " << method;
        replyHttpNoInternet(requestId);
        return;
    }

    QUrl url(urlString);
    if (!url.isValid()) {
        qDebug() << "Unable to handle HTTP url " << urlString;
        replyHttpNoInternet(requestId);
        return;
    }

    QString host = url.host();
    QString path = url.path();
    QString query = url.query();
    int statusCode = 0;
    QByteArray response;

    if (path.startsWith("/weather/v6/")) {
        statusCode = 200;
        // response = ZeppOsWeatherHandlerV6.handleHttpRequest(path, query);
    } else if (path.startsWith("/weather/v5/")) {
        statusCode = 200;
        // response = ZeppOsWeatherHandlerV6.handleHttpRequest(path, query);
    } else if (path.startsWith("/weather/")) {
        statusCode = 200;
        // response = ZeppOsWeatherHandlerV6.handleHttpRequest(path, query);
    } else if ((host == "api-mifit.huami.com") && path.startsWith("/apps/")) {
        statusCode = 200;
        // response = HttpAppsSettingsHandler.handleHttpRequest(path, query);
    } else {
        qDebug() << "Unhandled simple request URL" << url;
        statusCode = 0;
    }

    if (!response.isEmpty()) {
        replySimpleHttpSuccess(requestId, statusCode, response);
    } else {
        replyHttpNoInternet(requestId);
    }
}

void ZeppOsHttpService::handleRawDownloadRequest(int requestId, const QString& urlString)
{
    qDebug() << Q_FUNC_INFO;
}

void ZeppOsHttpService::onRawDownloadFinish(int requestId, bool success)
{
    qDebug() << Q_FUNC_INFO << requestId << success;

    QByteArray buf;
    buf += (char)CMD_RAW_DOWNLOAD_FINISH;
    buf += requestId;
    buf += (char)0x01; // success
    buf += (char)200;

    write(buf);
}

void ZeppOsHttpService::replyHttpNoInternet(int requestId)
{
    qDebug() << Q_FUNC_INFO << requestId;

    QByteArray cmd;
    cmd += (char)CMD_SIMPLE_RESPONSE;
    cmd += requestId;
    cmd += (char)RESPONSE_NO_INTERNET;
    cmd += (char)0x00;
    cmd += (char)0x00;
    cmd += (char)0x00;
    cmd += (char)0x00;

    write(cmd);
}

void ZeppOsHttpService::replySimpleHttpSuccess(int requestId, int status, const QString& content)
{
    qDebug() << Q_FUNC_INFO << requestId << status;

    replySimpleHttpSuccess(requestId, status, content.toUtf8());
}

void ZeppOsHttpService::replySimpleHttpSuccess(int requestId, int status, const QByteArray& contentBytes)
{
    qDebug() << Q_FUNC_INFO << requestId << status;

    QByteArray buf;

    buf += (char)CMD_SIMPLE_RESPONSE;
    buf += requestId;
    buf += (char)RESPONSE_SUCCESS;
    buf += (char)status;
    buf += TypeConversion::fromInt32(contentBytes.length());
    buf += contentBytes;

    write(buf);
}
