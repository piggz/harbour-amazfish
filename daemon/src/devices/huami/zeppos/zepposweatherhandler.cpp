#include "zepposweatherhandler.h"

#include "weather/currentweather.h"
#include "huamiweathercondition.h"

#include <QDate>
#include <QDateTime>
#include <QStringList>
#include <QTime>
#include <QtMath>

#include <cmath>

namespace {

const double KELVIN = 273.15;
const int DEFAULT_DAYS = 10;
const int DEFAULT_HOURS = 72;
const int MAX_ENTRIES = 100;

// Zepp OS reads the sun and moon times ("yyyy-MM-dd HH:mm:ss", no zone) as UTC on this watch.
// Gadgetbridge has the same switch as a device setting ("zeppos_sun_moon_utc").
const bool SUN_MOON_IN_UTC = true;

// Upper limit of the hourly list. The watch asks for 72 entries; lower it only to test
// whether the size of the answer makes the watch reject it.
const int HOURLY_LIMIT = 72;

// ---- json helpers -----------------------------------------------------------
// Every string in the output is generated in this file and never contains a
// character that needs escaping. The watch expects most numbers as strings.

QString quoted(const QString &value)
{
    return QString("\"") + value + QString("\"");
}

QString quotedNumber(int value)
{
    return quoted(QString::number(value));
}

QString field(const QString &name, const QString &value)
{
    return quoted(name) + QString(":") + value;
}

QString object(const QStringList &fields)
{
    return QString("{") + fields.join(",") + QString("}");
}

QString array(const QStringList &items)
{
    return QString("[") + items.join(",") + QString("]");
}

QString jsonNull()
{
    return QString("null");
}

QString range(const QString &from, const QString &to)
{
    return object(QStringList() << field("from", quoted(from)) << field("to", quoted(to)));
}

QString unitValue(const QString &unit, int value)
{
    return object(QStringList() << field("unit", quoted(unit)) << field("value", quotedNumber(value)));
}

// ---- conversions ------------------------------------------------------------

int kelvinToCelsius(qreal kelvin)
{
    return qRound(kelvin - KELVIN);
}

int msToKmh(qreal metersPerSecond)
{
    return qRound(metersPerSecond * 3.6);
}

int beaufort(qreal metersPerSecond)
{
    static const double limits[] = {0.3, 1.6, 3.4, 5.5, 8.0, 10.8, 13.9, 17.2, 20.8, 24.5, 28.5, 32.7};
    int scale = 0;
    while (scale < 12 && metersPerSecond >= limits[scale]) {
        scale++;
    }
    return scale;
}

// Same mapping as Gadgetbridge: the Huami codes plus a few Zepp OS specific ones
int zeppOsWeatherCode(int openWeatherMapCondition)
{
    switch (openWeatherMapCondition) {
    case 511: // freezing rain
        return 19;
    case 731: // sand/dust whirls
    case 751: // sand
        return 30; // sand blowing
    case 761: // dust
    case 762: // volcanic ash
        return 29; // dust
    case 741: // fog
        return 32; // dense fog
    default:
        return static_cast<unsigned char>(HuamiWeatherCondition::mapToAmazfitBipWeatherCode(openWeatherMapCondition));
    }
}

// ---- dates ------------------------------------------------------------------

QDateTime fromUnix(qlonglong seconds)
{
    return QDateTime::fromMSecsSinceEpoch(seconds * 1000);
}

// Gadgetbridge's "yyyy-MM-dd'T'HH:mm:ssZ", for example 2026-12-20T19:00:00+0100
QString pubTimeFormat(const QDateTime &dateTime)
{
    const int offsetMinutes = dateTime.offsetFromUtc() / 60;
    const int absoluteOffset = qAbs(offsetMinutes);
    return dateTime.toString("yyyy-MM-dd'T'HH:mm:ss")
            + QString(offsetMinutes < 0 ? "-" : "+")
            + QString("%1%2").arg(absoluteOffset / 60, 2, 10, QChar('0')).arg(absoluteOffset % 60, 2, 10, QChar('0'));
}

// Sun and moon times: no zone in the string, see SUN_MOON_IN_UTC
QString dayTimeFormat(const QDateTime &dateTime)
{
    return (SUN_MOON_IN_UTC ? dateTime.toUTC() : dateTime).toString("yyyy-MM-dd HH:mm:ss");
}

// Lunar day 1..30 from the mean synodic month, counted from the new moon of 2000-01-06 18:14 UTC
int lunarDay(const QDate &date)
{
    const double synodicMonth = 29.530588853;
    const QDateTime reference(QDate(2000, 1, 6), QTime(18, 14), Qt::UTC);
    const QDateTime noon(date, QTime(12, 0));
    double age = std::fmod((noon.toMSecsSinceEpoch() - reference.toMSecsSinceEpoch()) / 86400000.0, synodicMonth);
    if (age < 0) {
        age += synodicMonth;
    }
    return qMin(30, int(age) + 1);
}

// ---- query ------------------------------------------------------------------

int queryInt(const QUrlQuery &query, const QString &key, int defaultValue)
{
    bool ok = false;
    const int value = query.queryItemValue(key).toInt(&ok);
    return (ok && value > 0) ? qMin(value, MAX_ENTRIES) : defaultValue;
}

// ---- responses --------------------------------------------------------------

ZeppOsWeatherHandler::Response errorResponse(int status, int errorCode, const QString &message)
{
    ZeppOsWeatherHandler::Response response;
    response.httpStatus = status;
    response.body = object(QStringList()
                           << field("httpStatusCode", QString::number(status))
                           << field("errorCode", QString::number(errorCode))
                           << field("message", quoted(message))).toUtf8();
    return response;
}

// /weather/current
QString currentJson(const CurrentWeather *w)
{
    // There is no current pressure: take the one of the first daily forecast
    int pressure = 1013;
    if (w->forecastCount() > 0 && w->forecast(0).pressure() > 0) {
        pressure = w->forecast(0).pressure();
    }

    const QString celsius = QString::fromUtf8("\xe2\x84\x83");
    const QString degrees = QString::fromUtf8("\xc2\xb0");

    const QString wind = object(QStringList()
                                << field("direction", unitValue(degrees, qRound(w->windDeg())))
                                << field("speed", unitValue("km/h", msToKmh(w->windSpeed()))));

    const QString model = object(QStringList()
                                 << field("humidity", unitValue("%", w->humidity()))
                                 << field("pressure", unitValue("mb", pressure))
                                 << field("pubTime", quoted(pubTimeFormat(fromUnix(w->dateTime()))))
                                 << field("temperature", unitValue(celsius, kelvinToCelsius(w->temperature())))
                                 << field("uvIndex", quotedNumber(0)) // not available
                                 << field("visibility", unitValue("km", 0)) // not available
                                 << field("weather", quotedNumber(zeppOsWeatherCode(w->weatherCode())))
                                 << field("wind", wind));

    // No air quality data
    const QString aqi = object(QStringList()
                               << field("aqi", jsonNull()) << field("co", jsonNull())
                               << field("no2", jsonNull()) << field("o3", jsonNull())
                               << field("pm10", jsonNull()) << field("pm25", jsonNull())
                               << field("pubTime", jsonNull()) << field("so2", jsonNull()));

    return object(QStringList() << field("currentWeatherModel", model) << field("aqiModel", aqi));
}

// /weather/v2/forecast
QString forecastJson(const CurrentWeather *w, int days)
{
    const QDateTime pub = fromUnix(w->dateTime());
    // One slot is used by today
    const int extraDays = qMax(0, qMin(w->forecastCount(), days - 1));

    QStringList temperature, weather, windDirection, windSpeed, sunRiseSet, moonPhaseValue, moonRise;

    // Entry 0 is today, built from the current conditions
    temperature << range(QString::number(kelvinToCelsius(w->minTemperature())),
                         QString::number(kelvinToCelsius(w->maxTemperature())));
    const QString todayCode = QString::number(zeppOsWeatherCode(w->weatherCode()));
    weather << range(todayCode, todayCode);
    const QString todayDirection = QString::number(qRound(w->windDeg()));
    windDirection << range(todayDirection, todayDirection);
    const QString todaySpeed = QString::number(msToKmh(w->windSpeed()));
    windSpeed << range(todaySpeed, todaySpeed);

    for (int i = 0; i < extraDays; ++i) {
        const CurrentWeather::Forecast &forecast = w->forecast(i);
        temperature << range(QString::number(kelvinToCelsius(forecast.minTemperature())),
                             QString::number(kelvinToCelsius(forecast.maxTemperature())));
        const QString code = QString::number(zeppOsWeatherCode(forecast.weatherCode()));
        weather << range(code, code);
        const QString direction = QString::number(int(forecast.windDirection()));
        windDirection << range(direction, direction);
        windSpeed << range(QString::number(msToKmh(forecast.windMinSpeed())),
                           QString::number(msToKmh(forecast.windMaxSpeed())));
    }

    for (int i = 0; i <= extraDays; ++i) {
        // Only today's sun times are known: later days are shifted by whole days,
        // which is off by a few minutes per day
        sunRiseSet << range(dayTimeFormat(fromUnix(w->sunrise() + qlonglong(i) * 86400)),
                            dayTimeFormat(fromUnix(w->sunset() + qlonglong(i) * 86400)));
        moonPhaseValue << quotedNumber(lunarDay(pub.date().addDays(i)));
        // No moon rise/set: Gadgetbridge sends the epoch in that case
        moonRise << range(dayTimeFormat(fromUnix(0)), dayTimeFormat(fromUnix(0)));
    }

    const QString moon = object(QStringList()
                                << field("moonPhaseValue", array(moonPhaseValue))
                                << field("moonRise", array(moonRise)));

    return object(QStringList()
                  << field("pubTime", quoted(pubTimeFormat(pub)))
                  << field("humidity", array(QStringList()))
                  << field("temperature", array(temperature))
                  << field("weather", array(weather))
                  << field("windDirection", array(windDirection))
                  << field("sunRiseSet", array(sunRiseSet))
                  << field("windSpeed", array(windSpeed))
                  << field("moonRiseSet", moon)
                  << field("airQualities", array(QStringList())));
}

// /weather/forecast/hourly
QString hourlyJson(const CurrentWeather *w, int hours)
{
    QStringList weather, temperature, humidity, fxTime, windDirection, windSpeed, windScale;

    // The first entry is the next full hour
    QDateTime fx = QDateTime::currentDateTime();
    fx.setTime(QTime(fx.time().hour(), 0, 0));
    fx = fx.addSecs(3600);

    for (int i = 0; i < hours; ++i, fx = fx.addSecs(3600)) {
        const qlonglong ts = fx.toMSecsSinceEpoch() / 1000;

        // Without hourly data (or before the first entry) the current conditions are repeated,
        // some watches refuse to open the weather app without hourly entries
        int code = w->weatherCode();
        qreal temp = w->temperature();
        int hum = w->humidity();
        qreal direction = w->windDeg();
        qreal speed = w->windSpeed();

        // The API only has 3 hour steps: take the step this hour is in and interpolate the temperature
        if (w->hourCount() > 0) {
            int slot = -1;
            for (int h = 0; h < w->hourCount() && w->hour(h).dateTime() <= ts; ++h) {
                slot = h;
            }
            const CurrentWeather::Hour &current = w->hour(qMax(slot, 0));
            code = current.weatherCode();
            temp = current.temperature();
            hum = current.humidity();
            direction = current.windDirection();
            speed = current.windSpeed();

            if (slot >= 0 && slot + 1 < w->hourCount()) {
                const CurrentWeather::Hour &next = w->hour(slot + 1);
                const qlonglong span = next.dateTime() - current.dateTime();
                if (span > 0) {
                    temp += (next.temperature() - current.temperature()) * qreal(ts - current.dateTime()) / qreal(span);
                }
            }
        }

        weather << quotedNumber(zeppOsWeatherCode(code));
        temperature << quotedNumber(kelvinToCelsius(temp));
        humidity << quotedNumber(hum);
        fxTime << quoted(pubTimeFormat(fx));
        windDirection << quotedNumber(qRound(direction));
        windSpeed << quotedNumber(msToKmh(speed));
        const QString scale = QString::number(beaufort(speed));
        windScale << quoted(scale + "-" + scale);
    }

    return object(QStringList()
                  << field("pubTime", quoted(pubTimeFormat(fromUnix(w->dateTime()))))
                  << field("weather", array(weather))
                  << field("temperature", array(temperature))
                  << field("humidity", array(humidity))
                  << field("fxTime", array(fxTime))
                  << field("windDirection", array(windDirection))
                  << field("windSpeed", array(windSpeed))
                  << field("windScale", array(windScale)));
}

// /weather/index: only the UV index exists, and there is no data for it
QString indexJson(const CurrentWeather *w, int days)
{
    const QDateTime pub = fromUnix(w->dateTime());
    const int entryCount = 1 + qMax(0, qMin(w->forecastCount(), days - 1));

    QStringList entries;
    for (int i = 0; i < entryCount; ++i) {
        entries << object(QStringList()
                          << field("date", quoted(pub.date().addDays(i).toString("yyyy-MM-dd")))
                          << field("osi", jsonNull())
                          << field("uvi", quotedNumber(0))
                          << field("pai", jsonNull())
                          << field("cwi", jsonNull())
                          << field("fi", jsonNull()));
    }

    return object(QStringList()
                  << field("pubTime", quoted(pubTimeFormat(pub)))
                  << field("dataList", array(entries)));
}

// /weather/alerts: no alerts
QString alertsJson()
{
    return object(QStringList() << field("alerts", array(QStringList())));
}

// /weather/tide: one empty entry per day, no tide station
QString tideJson(const CurrentWeather *w, int days)
{
    const QDateTime pub = fromUnix(w->dateTime());

    QStringList entries;
    for (int i = 0; i < days; ++i) {
        entries << object(QStringList()
                          << field("date", quoted(pub.date().addDays(i).toString("yyyy-MM-dd")))
                          << field("tideTable", array(QStringList()))
                          << field("tideHourly", array(QStringList())));
    }

    return object(QStringList()
                  << field("pubTime", quoted(pubTimeFormat(pub)))
                  << field("poiName", jsonNull())
                  << field("poiKey", jsonNull())
                  << field("tideData", array(entries)));
}

} // namespace

ZeppOsWeatherHandler::Response ZeppOsWeatherHandler::handleHttpRequest(const QString &path, const QUrlQuery &query, const CurrentWeather *weather)
{
    if (!weather || weather->dateTime() == 0) {
        return errorResponse(404, -2001, "Not found");
    }

    QString json;
    if (path == "/weather/v2/forecast") {
        json = forecastJson(weather, queryInt(query, "days", DEFAULT_DAYS));
    } else if (path == "/weather/index") {
        json = indexJson(weather, queryInt(query, "days", 3));
    } else if (path == "/weather/current") {
        json = currentJson(weather);
    } else if (path == "/weather/forecast/hourly") {
        // The watch sends "hourly", Gadgetbridge reads "hours"
        json = hourlyJson(weather, qMin(HOURLY_LIMIT, queryInt(query, "hourly", queryInt(query, "hours", DEFAULT_HOURS))));
    } else if (path == "/weather/alerts") {
        json = alertsJson();
    } else if (path == "/weather/tide") {
        json = tideJson(weather, queryInt(query, "days", DEFAULT_DAYS));
    } else {
        return errorResponse(404, -2001, "Not found");
    }

    Response response;
    response.body = json.toUtf8();
    return response;
}