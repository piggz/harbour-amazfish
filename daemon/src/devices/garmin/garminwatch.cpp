#include "garminwatch.h"

GarminWatchDevice::GarminWatchDevice(const QString &pairedName, QObject *parent) : GarminDevice(pairedName, parent)
{
}

Amazfish::Features GarminWatchDevice::supportedFeatures() const
{
    return GarminDevice::supportedFeatures() | Amazfish::Feature::FEATURE_SPO2;
}

Amazfish::DataTypes GarminWatchDevice::supportedDataTypes() const
{
    return Amazfish::DataType::TYPE_SPO2
        | Amazfish::DataType::TYPE_HRV
        | Amazfish::DataType::TYPE_HEART_RATE;
}

QString GarminWatchDevice::deviceType() const
{
    return "Garmin Watch";
}
