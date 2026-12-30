#ifndef BANGLEFIRMWAREINFO_H
#define BANGLEFIRMWAREINFO_H

#include "abstractfirmwareinfo.h"

#include <QMap>

// A Bangle.js 2 firmware from espruino.com (espruino_2vXX_banglejs2.zip, the nRF DFU package), as the Firmware Update
// app of the App Loader reads it: the application of manifest.json behind a 16-byte header for the DFU bootloader.
// The installer writes it to the file .firmware; after a reboot the bootloader copies it to the internal flash.
class BangleFirmwareInfo : public AbstractFirmwareInfo {
public:
    BangleFirmwareInfo(const QByteArray& bytes, const QString& path);
    bool supportedOnDevice(const QString& device) const override;

    // header + application, the content of .firmware
    QByteArray storageContents() const;

    // The files of a zip archive, stored or deflated; empty when it is not one. Public for the unit test.
    static QMap<QString, QByteArray> unzip(const QByteArray& zip);

private:
    QByteArray m_storageContents;
};

#endif // BANGLEFIRMWAREINFO_H
