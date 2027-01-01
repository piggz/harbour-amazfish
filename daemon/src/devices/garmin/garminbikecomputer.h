#ifndef GARMINBIKECOMPUTER_H
#define GARMINBIKECOMPUTER_H

#include "garmindevice.h"

// Garmin bike computers (Edge, Edge Explore): no heart rate, steps or SpO2 of their own.
class GarminBikeComputerDevice : public GarminDevice
{
    Q_OBJECT
public:
    explicit GarminBikeComputerDevice(const QString &pairedName, QObject *parent = 0);

    Amazfish::Features supportedFeatures() const override;
    Amazfish::DataTypes supportedDataTypes() const override;
    QString deviceType() const override;
};

#endif // GARMINBIKECOMPUTER_H
