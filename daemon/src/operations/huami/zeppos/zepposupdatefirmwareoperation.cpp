#include "zepposupdatefirmwareoperation.h"
#include "bipfirmwareservice.h"
#include "typeconversion.h"

#include <QDebug>

ZeppOsUpdateFirmwareOperation::ZeppOsUpdateFirmwareOperation(const AbstractFirmwareInfo* info, QBLEService* service, QBLEService* mibandService, AbstractDevice* device)
    : HuamiUpdateFirmwareOperation2020(info, service, mibandService, device)
{
}

bool ZeppOsUpdateFirmwareOperation::handleMetaData(const QByteArray& value)
{
    bool isResponse = value.length() >= 3 && (uint8_t)value[0] == BipFirmwareService::RESPONSE;

    if (isResponse && (uint8_t)value[1] == COMMAND_REQUEST_PARAMETERS && (uint8_t)value[2] == BipFirmwareService::SUCCESS) {
        qDebug() << Q_FUNC_INFO << value.toHex();

        mChunkLength = value.length() >= 6 ? TypeConversion::toUint16(value[4], value[5]) : 0;
        if (mChunkLength == 0) {
            m_service->message(QObject::tr("Update operation failed, unexpected metadata"));
            return true;
        }

        // Zepp OS does not use COMMAND_START_FILE
        sendFwInfo();
        return false;
    }

    // Zepp OS replies can be longer than the base class accepts, the extra bytes are not needed
    bool isProgress = isResponse && (uint8_t)value[1] == REPLY_UPDATE_PROGRESS;
    return HuamiUpdateFirmwareOperation2020::handleMetaData(value.left(isProgress ? 6 : 3));
}

bool ZeppOsUpdateFirmwareOperation::sendFwInfo()
{
    QByteArray bytes;
    bytes += UCHARVAL_TO_BYTEARRAY(COMMAND_SEND_FIRMWARE_INFO);
    bytes += UCHARVAL_TO_BYTEARRAY(m_info->type());
    bytes += TypeConversion::fromInt32(m_fwBytes.size());
    bytes += TypeConversion::fromInt32(m_info->getCrc32());
    bytes += TypeConversion::fromInt16(mChunkLength);
    bytes += UCHARVAL_TO_BYTEARRAY(0x00); // 0: update in foreground, 1: in background
    bytes += UCHARVAL_TO_BYTEARRAY(0xff); // unknown

    qDebug() << Q_FUNC_INFO << "Sending FW info" << bytes.toHex();

    m_service->writeValue(BipFirmwareService::UUID_CHARACTERISTIC_FIRMWARE, bytes);
    return true;
}
