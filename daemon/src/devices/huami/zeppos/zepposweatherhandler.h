#ifndef ZEPPOSWEATHERHANDLER_H
#define ZEPPOSWEATHERHANDLER_H
 
#include <QByteArray>
#include <QString>
#include <QUrlQuery>
 
class CurrentWeather;
 
// Builds the http responses for the weather requests that a Zepp OS watch sends to
// api-mifit.huami.com. The json layout follows Gadgetbridge's ZeppOsWeatherHandler.
class ZeppOsWeatherHandler
{
public:
    struct Response {
        int httpStatus = 200;
        QByteArray body;
    };
 
    // weather may be null or empty (dateTime() == 0): the result is then a 404 response
    static Response handleHttpRequest(const QString &path, const QUrlQuery &query, const CurrentWeather *weather);
};
 
#endif // ZEPPOSWEATHERHANDLER_H
 