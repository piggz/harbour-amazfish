#ifndef ACTIVITYCOORDINATE_H
#define ACTIVITYCOORDINATE_H

#include <QGeoCoordinate>
#include <QDateTime>

class ActivityCoordinate
{
public:
   ActivityCoordinate();
    
    void setCoordinate(const QGeoCoordinate &coordinate);
    QGeoCoordinate coordinate() const;
    
    void setTimeStamp(const QDateTime& timeStamp);
    QDateTime timeStamp() const;
    
    void setHeartRate(int hr);
    int heartRate() const;

    void setCadence(short cadence);
    short cadence() const;

    void setSpeed(float speed);
    float speed() const;
    
    void setTemperature(float temperature);
    float temperature() const;

    // Steps since the previous point
    void setSteps(int steps);
    int steps() const;

    enum AltitudeSource {
        GpsAltitude,
        BarometerAltitude
    };
    void setAltitudeSource(AltitudeSource source);
    AltitudeSource altitudeSource() const;

    bool operator==(const ActivityCoordinate &other) const;
    bool operator!=(const ActivityCoordinate &other) const;

private:
    
    QGeoCoordinate m_coordinate;
    QDateTime m_timeStamp;
    int m_heartRate = 0;
    short m_cadence = 0;
    float m_speed = 0;
    float m_temperature = 0;
    int m_steps = 0;
    AltitudeSource m_altitudeSource = GpsAltitude;
};

#endif
