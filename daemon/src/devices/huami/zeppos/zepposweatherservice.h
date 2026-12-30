#ifndef ZEPPOSWEATHERSERVICE_H
#define ZEPPOSWEATHERSERVICE_H

#include "abstractzepposservice.h"
#include "huami/zepposdevice.h"

#include <QDateTime>
#include <QString>

class CurrentWeather;

// Zepp OS watches do not get the weather pushed: they ask for it with http requests for the
// location they know (see ZeppOsHttpService). This service tells the watch which location that
// is. Once it is set, the watch starts to request the weather data.
class ZeppOsWeatherService : public AbstractZeppOsService {
public:
    static const uint8_t CMD_SET_DEFAULT_LOCATION = 0x09;
    static const uint8_t CMD_DEFAULT_LOCATION_ACK = 0x0a;

    explicit ZeppOsWeatherService(ZeppOSDevice *device);

    QString name() const override;
    void handlePayload(const QByteArray &payload) override;
    void initialize() override;

    // Tells the watch the location of this weather, which makes it fetch the data again.
    // For an unchanged location this is sent at most once per MIN_UPDATE_MINUTES.
    void sendDefaultLocation(const CurrentWeather *weather);

private:
    QDateTime m_lastLocationSent;
    QString m_lastLocation;
};

#endif // ZEPPOSWEATHERSERVICE_H
