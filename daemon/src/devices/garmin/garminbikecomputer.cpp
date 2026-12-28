#include "garminbikecomputer.h"

GarminBikeComputerDevice::GarminBikeComputerDevice(const QString &pairedName, QObject *parent) : GarminDevice(pairedName, parent)
{
}

Amazfish::Features GarminBikeComputerDevice::supportedFeatures() const
{
    Amazfish::Features features = GarminDevice::supportedFeatures();
    features &= ~Amazfish::Features(Amazfish::Feature::FEATURE_HRM | Amazfish::Feature::FEATURE_STEPS);
    return features;
}

Amazfish::DataTypes GarminBikeComputerDevice::supportedDataTypes() const
{
    return Amazfish::DataType::TYPE_NONE;
}

QString GarminBikeComputerDevice::deviceType() const
{
    return "Garmin Bike Computer";
}
