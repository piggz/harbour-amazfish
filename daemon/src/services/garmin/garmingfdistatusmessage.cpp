#include "garmingfdistatusmessage.h"
#include "garmindevicestatusmessage.h"
#include "garminauthnegotiationmessage.h"
#include "garminfileupload.h"

static inline QString transferStatusName(quint8 transferStatus)
{
    switch (transferStatus) {
    case 0: return QStringLiteral("OK");
    case 1: return QStringLiteral("RESEND");
    case 2: return QStringLiteral("ABORT");
    case 3: return QStringLiteral("CRC_MISMATCH");
    case 4: return QStringLiteral("OFFSET_MISMATCH");
    default: return QStringLiteral("UNKNOWN");
    }
}

static inline QString responseMessageName(quint16 originalMsgId)
{
    switch (originalMsgId) {
    case 0x13A9: return QStringLiteral("NotificationUpdate");
    case 0x13AA: return QStringLiteral("NotificationControl");
    case 0x13AC: return QStringLiteral("NotificationSubscription");
    case 0x13A0: return QStringLiteral("DeviceInformation");
    case 0x13BA: return QStringLiteral("Configuration");
    default:     return QStringLiteral("Unknown");

    }
}

void GarminGfdiStatusMessage::parse(const QByteArray& data)
{
    qDebug() << Q_FUNC_INFO << "Garmin: GFDI Status content " << data.toHex();
    // This handles Status / Response MEssages from teh watch.
    // Not all below messages are expected, but for debugging we notify for all
    quint16 originalMessageType = u16le(data.constData(),0);

    bool handled = false;

    switch (static_cast<MessageId> (originalMessageType)) {
    case MessageId::AuthNegotiation:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        handleAuthNegotiation(data);
        handled=true;
        break;
        /*
    case MessageId::Configuration:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        break;
        */
    case MessageId::CreateFile:
        // Answers to a file we send: the next step of the upload, no ACK.
        if (mCommunicator) mCommunicator->fileUpload()->onCreateFileStatus(data);
        handled = true;
        break;
        /*
    case MessageId::CurrentTimeRequest:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        break;

    case MessageId::DeviceInformation:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        break;
    case MessageId::DeviceSettings:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        break;
        */
    case MessageId::DownloadRequest:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        break;
    case MessageId::FileTransferData:
        if (mCommunicator) mCommunicator->fileUpload()->onFileTransferDataStatus(data);
        handled = true;
        break;
    case MessageId::Filter:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        break;
        /*
    case MessageId::FindMyPhoneCancel:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        break;
    case MessageId::FindMyPhoneRequest:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        break;
        */
    case MessageId::FitData:
    case MessageId::FitDefinition:
        // No ACK: the reply to this status is the next part of the transfer.
        handleFitStatus(originalMessageType, data);
        handled = true;
        break;
        /*
    case MessageId::MusicControl:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        break;
    case MessageId::MusicControlCapabilities:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        //Music control not fully implemented - sending ACK
        response_payload.clear();
        writeU16le(response_payload,static_cast<quint16>(MessageId::MusicControlCapabilities));
        response_payload.append(char(Status::Ack));
        gfdi = wrapInGfdiEnvelope(static_cast<quint16>(MessageId::Response), response_payload);
        if (mCommunicator) mCommunicator->sendMessage("MUSIC ACC",gfdi);
        break;
    case MessageId::MusicControlEntityUpdate:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        break;
    case MessageId::NotificationControl:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        break;
        */
    case MessageId::NotificationData:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        handled=true;
        handleNotificationData(data);
        break;
        /*
    case MessageId::NotificationSubscription:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        break;
    case MessageId::NotificationUpdate:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        handleNotificationUpdate(data);
        break;
        */

    case MessageId::ProtobufRequest:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        handled=true;
        handleProtobufResponse(data);
        break;

    case MessageId::ProtobufResponse:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        handled=true;
        handleProtobufResponse(data);
        break;
    /*
    case MessageId::Response:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        break;
        */
    case MessageId::SetFileFlag:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        break;
    case MessageId::SupportedFileTypesRequest:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        handled=true;
        handleSupportedFileTypesRequest(data);
        break;
        /*
    case MessageId::Synchronization:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        break;
    case MessageId::SystemEvent:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        break;
        */
    case MessageId::UploadRequest:
        if (mCommunicator) mCommunicator->fileUpload()->onUploadRequestStatus(data);
        handled = true;
        break;
        /*
    case MessageId::WeatherRequest:
        qDebug() << Q_FUNC_INFO << "Garmin: Detected " << messageIdToString(originalMessageType).value();
        break;
        */
    default:
        //all message types not handled above should only be ACK requests and should not be Acked
        Status status= static_cast<Status>(data[2]);
        if (status == Status::Ack)
        {
            qDebug() << Q_FUNC_INFO << "Garmin: Got ack for message type " << messageIdToString(originalMessageType).value() << ", not acking the ack.";
        }
        else {
            qDebug() << Q_FUNC_INFO << "Garmin: Got unexpected result for message type " << originalMessageType << "," << messageIdToString(originalMessageType).value() << ": " << statusName(status);
        }
    }
    if (!handled) {
        //send generic Ack
        QByteArray resp = GfdiMessageGenerator::ackResponse(originalMessageType);
        mCommunicator->sendMessage("STATUS ACK",resp);
    }

}

void GarminGfdiStatusMessage::handleFitStatus(const quint16 originalMessageType, const QByteArray& data)
{
    // A FIT answer is one byte richer than a plain ack: [origMsgId][status]
    // [subStatus]. The sub status tells whether the records were applied.
    const quint8 status = u8le(data, 2);
    const quint8 subStatus = data.size() > 3 ? u8le(data, 3) : 0;

    if (mCommunicator) {
        mCommunicator->onFitStatusReceived(static_cast<MessageId>(originalMessageType), status, subStatus);
    }
}

void GarminGfdiStatusMessage::handleSupportedFileTypesRequest(const QByteArray &data) {
    QByteArray resp;

    Status status= static_cast<Status>(data[2]);

    if (status == Status::Ack) {
        return;
    }
    //Todo: Get the list of supported files
    // For now just ack the message
    resp=GfdiMessageGenerator::ackResponse((quint16)MessageId::SupportedFileTypesRequest);
    mCommunicator->sendMessage("SUPPPORTED FILE TYPE ACK", resp);
}

void GarminGfdiStatusMessage::handleAuthNegotiation(const QByteArray &data) {
    GarminAuthNegotiationMessage msg(mCommunicator);
    msg.parse(data);
}


void GarminGfdiStatusMessage::handleNotificationData(const QByteArray &data) {
    //quint16 original_msg_id = u16le(data.constData(),0);
    quint8 status = u8le (data.constData(),2);
    const quint8 transferStatus = data.size() > 3 ? u8le (data.constData(),3) : 0;
    qDebug() << Q_FUNC_INFO << "Garmin: Response to NotificationData (0x13AB)" << " Status:" << status << (status == 0 ? "(ACK)" : "(ERROR)");
    qDebug() << Q_FUNC_INFO << "Garmin: Transfer Status:" << transferStatus << transferStatusName(transferStatus);

    if (status == 0 && transferStatus == 0) {
        qDebug() << Q_FUNC_INFO << "Garmin: NotificationData upload confirmed by watch!";
        qDebug() << Q_FUNC_INFO << "Garmin: Now sending final status ACK to complete handshake...";

        QByteArray finalStatusPayload;
        writeU16le(finalStatusPayload, 0x13AB); // NotificationData
        finalStatusPayload.append(char(Status::Ack));  // Status: ACK
        finalStatusPayload.append(char(0x00));  // TransferStatus: OK

        const QByteArray finalStatusMsg =
            wrapInGfdiEnvelope(MessageId::Response, finalStatusPayload);

        qDebug() << Q_FUNC_INFO << "Garmin: Sending final status ACK (5000) to watch";

        CommunicatorV2* comm= mCommunicator;

        if (comm) {
            bool sendRes = comm->sendMessage("UPLOAD COMPLETE",finalStatusMsg);
            if (sendRes) {
                qDebug() << Q_FUNC_INFO <<"Garmin: Final status ACK sent successfully!";
                qDebug() << Q_FUNC_INFO << "Garmin: Upload handshake complete - notification should appear on watch!";
            } else {
                qDebug() << Q_FUNC_INFO << "Garmin: Failed to send final status ACK";
            }
        } else {
            qDebug() << Q_FUNC_INFO << "Garmin: Communicator not available";
        }
    } else if (transferStatus == 3) {
        qDebug() << Q_FUNC_INFO << "Garmin: CRC mismatch - watch rejected the data!";
    } else if (transferStatus == 4) {
        qDebug() << Q_FUNC_INFO << "Garmin: Offset mismatch - chunking issue!";
    } else if (status != 0) {
        qDebug() << Q_FUNC_INFO << "Garmin: Watch returned error status:" << status;
    } else if (transferStatus == 1) {
        qDebug() << Q_FUNC_INFO << "Garmin: Watch requesting RESEND";
    } else if (transferStatus == 2) {
        qDebug() << Q_FUNC_INFO << "Garmin: Watch sent ABORT";
    }
}

void GarminGfdiStatusMessage::handleProtobufResponse(const QByteArray &data) {
    qDebug() << Q_FUNC_INFO << data.toHex();
    if (mCommunicator) mCommunicator->onProtobufStatusMessageReceived(data);
}
