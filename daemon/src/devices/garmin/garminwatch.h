#ifndef GARMINWATCH_H
#define GARMINWATCH_H

#include "garmindevice.h"

// Garmin watches (fenix, epix, Forerunner, Venu, ...).
class GarminWatchDevice : public GarminDevice
{
    Q_OBJECT
public:
    explicit GarminWatchDevice(const QString &pairedName, QObject *parent = 0);

    Amazfish::Features supportedFeatures() const override;
    Amazfish::DataTypes supportedDataTypes() const override;
    QString deviceType() const override;
};

#endif // GARMINWATCH_H
