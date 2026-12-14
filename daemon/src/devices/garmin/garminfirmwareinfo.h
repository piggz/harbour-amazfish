#ifndef GARMINFIRMWAREINFO_H
#define GARMINFIRMWAREINFO_H

#include "abstractfirmwareinfo.h"

// A file Amazfish can install on a Garmin watch: a Connect IQ app (.prg).
class GarminFirmwareInfo : public AbstractFirmwareInfo
{
public:
    GarminFirmwareInfo(const QByteArray &bytes, const QString &path);
    bool supportedOnDevice(const QString &device) const override;
};

#endif // GARMINFIRMWAREINFO_H
