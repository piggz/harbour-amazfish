#include "zepposweatherservice.h"

#include "weather/currentweather.h"

#include <QDebug>

namespace {

// Minimum time between two location updates for an unchanged location. Every update makes the
// watch fetch all weather data again over Bluetooth, which costs battery.
const int MIN_UPDATE_MINUTES = 60;

} // namespace

ZeppOsWeatherService::ZeppOsWeatherService(ZeppOSDevice *device)
    : AbstractZeppOsService(device, false)
{
    m_endpoint = 0x000e;
}

QString ZeppOsWeatherService::name() const
{
    return "Weather";
}

void ZeppOsWeatherService::initialize()
{
    // New connection: send the location again with the next weather update
    m_lastLocationSent = QDateTime();
    m_lastLocation.clear();
}

void ZeppOsWeatherService::handlePayload(const QByteArray &payload)
{
    if (payload.isEmpty()) {
        return;
    }

    switch (static_cast<uint8_t>(payload[0])) {
    case CMD_DEFAULT_LOCATION_ACK:
        qDebug() << Q_FUNC_INFO << "Weather default location ACK, status ="
                 << (payload.size() > 1 ? int(static_cast<uint8_t>(payload[1])) : -1);
        return;
    }

    qDebug() << "Unexpected weather byte" << payload.toHex();
}

void ZeppOsWeatherService::sendDefaultLocation(const CurrentWeather *weather)
{
    if (!weather || !weather->city() || weather->dateTime() == 0) {
        return;
    }

    const City *city = weather->city();
    const QString latitude = QString::number(double(city->latitude()), 'f', 4);
    const QString longitude = QString::number(double(city->longitude()), 'f', 4);
    const QString location = latitude + QString(",") + longitude + QString(",") + city->name();

    const QDateTime now = QDateTime::currentDateTime();
    if (location == m_lastLocation && m_lastLocationSent.isValid()
            && m_lastLocationSent.secsTo(now) < MIN_UPDATE_MINUTES * 60) {
        return;
    }
    m_lastLocation = location;
    m_lastLocationSent = now;

    // Like Gadgetbridge: the id in the key is the time of the update, so every update is a new key
    const qlonglong keyId = static_cast<quint32>(now.toMSecsSinceEpoch() / 1000);
    const QString locationKey = latitude + QString(",") + longitude + QString(",xiaomi_accu:") + QString::number(keyId);

    QByteArray cmd;
    cmd += char(CMD_SET_DEFAULT_LOCATION);
    cmd += char(0x02); // unknown, 2 for the current location and 4 for the default one in Gadgetbridge
    cmd += QByteArray(3, 0x00); // unknown
    cmd += locationKey.toUtf8();
    cmd += char(0x00);
    cmd += city->name().toUtf8();
    cmd += char(0x00);

    // The location is personal data: do not log it
    qDebug() << Q_FUNC_INFO << "Setting the weather default location";

    write(cmd);
}
