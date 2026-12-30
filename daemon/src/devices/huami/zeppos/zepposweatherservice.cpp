#include "zepposweatherservice.h"

ZeppOsWeatherService::ZeppOsWeatherService(ZeppOSDevice* device)
    : AbstractZeppOsService(device, false)
{
    m_endpoint = 0x000e;
}

QString ZeppOsWeatherService::name() const
{
    return "weather";
}

void ZeppOsWeatherService::handlePayload(const QByteArray& payload)
{
    qDebug() << Q_FUNC_INFO;

    switch (payload[0]) {
    case CMD_DEFAULT_LOCATION_ACK:
        qDebug() << "Weather default location ACK, status = " << payload.toHex();
        return;
    }

    qDebug() << "Unexpected user info payload byte:" << payload.toHex();
}

void ZeppOsWeatherService::sendWeather(CurrentWeather* weather)
{
    // Weather is not sent directly to the bands, they send HTTP requests for each location.
    // When we have a weather update, set the default location to that location on the band.

    qDebug() << Q_FUNC_INFO;

    if (!weather) {
        return;
    }

    float lat = weather->city()->latitude();
    float lon = weather->city()->longitude();

    qint64 locationKeyId = weather->dateTime() & 0xFFFFFFFFL;
    QString locationKey = QString("%1,%2,xiaomi_accu:%3").arg(lat, 0, 'f', 4).arg(lon, 0, 'f', 4).arg(locationKeyId);
    QString locationName = weather->city()->name();

    qDebug() << locationName << locationKey;

    QByteArray weatherInfo;

    weatherInfo += CMD_SET_DEFAULT_LOCATION;
    weatherInfo += (char)0x02;
    weatherInfo += (char)0x00;
    weatherInfo += (char)0x00;
    weatherInfo += (char)0x00;
    weatherInfo += locationKey.toUtf8();
    weatherInfo += (char)0x00;
    weatherInfo += locationName.toUtf8();
    weatherInfo += (char)0x00;

    write(weatherInfo);
}
