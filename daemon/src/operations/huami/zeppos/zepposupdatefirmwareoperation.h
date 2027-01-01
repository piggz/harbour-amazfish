#ifndef ZEPPOSUPDATEFIRMWAREOPERATION_H
#define ZEPPOSUPDATEFIRMWAREOPERATION_H

#include "huami/huamiupdatefirmwareoperation2020.h"

//! Sends a file over the firmware service. Zepp OS uses nearly the same protocol as the older Huami watches.
class ZeppOsUpdateFirmwareOperation : public HuamiUpdateFirmwareOperation2020 {
public:
    ZeppOsUpdateFirmwareOperation(const AbstractFirmwareInfo* info, QBLEService* service, QBLEService* mibandService, AbstractDevice* device);

    bool handleMetaData(const QByteArray& value) override;

protected:
    bool sendFwInfo() override;
};

#endif // ZEPPOSUPDATEFIRMWAREOPERATION_H
