#ifndef ZEPPOSWEATHERSERVICE_H
#define ZEPPOSWEATHERSERVICE_H

#include "abstractzepposservice.h"
#include "weather/currentweather.h"

class ZeppOsWeatherService  : public AbstractZeppOsService
{
public:

    static const uint8_t CMD_SET_DEFAULT_LOCATION = 0x09;
    static const uint8_t CMD_DEFAULT_LOCATION_ACK = 0x0a;

    ZeppOsWeatherService(ZeppOSDevice *device);
    QString name() const override;
    void handlePayload(const QByteArray &payload) override;

    void sendWeather(CurrentWeather *weather);

};

#endif // ZEPPOSWEATHERSERVICE_H
