#ifndef GARMINFIRMWAREINFO_H
#define GARMINFIRMWAREINFO_H

#include "abstractfirmwareinfo.h"

// A file Amazfish can install on a Garmin watch: a Connect IQ app (.prg) or a
// course in FIT format (.fit).
class GarminFirmwareInfo : public AbstractFirmwareInfo
{
public:
    GarminFirmwareInfo(const QByteArray &bytes, const QString &path);
    bool supportedOnDevice(const QString &device) const override;

    // The GFDI file type and sub type the watch stores the file as.
    quint8 fileType() const;
    quint8 fileSubType() const;
};

#endif // GARMINFIRMWAREINFO_H
