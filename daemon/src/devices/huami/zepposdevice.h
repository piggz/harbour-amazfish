#ifndef ZEPPOSDEVICE_H
#define ZEPPOSDEVICE_H

#include "zeppos/huami2021chunkeddecoder.h"
#include "zeppos/huami2021chunkedencoder.h"
#include "zeppos/zepposfiletransferservice.h"
#include "huami/huamidevice.h"

class AbstractZeppOsService;
class ZeppOsServicesService;
class ZeppOsAuthService;
class ZeppOsNotificationService;
class ZeppOsStepsService;
class ZeppOsBatteryService;
class ZeppOsHeartRateService;
class ZeppOsHttpService;
class ZeppOsTimeService;
class ZeppOsUserInfoService;
class ZeppOsAgpsService;
class ZeppOsFileTransferService;
class ZeppOsConfigService;
class ZeppOsWeatherService;
class AbstractZeppOsOperation;

class ZeppOSDevice: public HuamiDevice, public Huami2021Handler, public ZeppOsFileTransferService::Callback
{
public:
    ZeppOSDevice(const QString &pairedName, QObject *parent = nullptr);

    QString deviceType() const override;
    Amazfish::Features supportedFeatures() const override;
    Amazfish::DataTypes supportedDataTypes() const override;
    bool isZeppOs() override;

    AbstractFirmwareInfo *firmwareInfo(const QByteArray &bytes, const QString &path) override;
    void prepareFirmwareDownload(const AbstractFirmwareInfo *info) override;
    void startDownload() override;

    //Overrides from AbstractDevice
    void sendAlert(const Amazfish::WatchNotification &notification) override;
    void incomingCall(const QString &caller) override;
    void incomingCallEnded() override;
    void requestManualHeartrate() const override;
    void applyDeviceSetting(Amazfish::Settings s) override;

    void writeToChunked2021(short endpoint, QByteArray data, bool encryptIgnored);
    AbstractZeppOsService *zosService(short endpoint) const;
    void addSupportedService(short endpoint, bool encryted);
    void handle2021Payload(short type, const QByteArray &data) override;
    Q_SLOT void authenticated(bool ready) override;
    void ready();
    bool operationRunning() override;

    void setEncryptionParameters(int encryptedSequenceNumber, QByteArray sharedSessionKey);

    AbstractActivitySummaryParser* activitySummaryParser() const override;
    AbstractActivityDetailParser *activityDetailParser() const override;


    //File Transfer Callback Interface
    void fileUploadFinish(bool success) override;
    void fileUploadProgress(int progress) override;
    void fileDownloadFinish(const QString &url, const QString &filename, const QByteArray &data) override;

    //Weather service
    void sendWeather(CurrentWeather *weather) override;
    const CurrentWeather *weather() const;

protected:
    void initialise() override;
    QBLEService* drv_createService(const QString &uuid, const QString &path) override;

private:
    QDateTime init_dt = QDateTime::fromMSecsSinceEpoch(0);

    Huami2021ChunkedEncoder *m_encoder = nullptr;
    Huami2021ChunkedDecoder *m_decoder = nullptr;

    ZeppOsServicesService *m_servicesService = nullptr;
    ZeppOsNotificationService *m_notificationService = nullptr;
    ZeppOsAuthService *m_authService = nullptr;
    ZeppOsStepsService *m_stepsService = nullptr;
    ZeppOsBatteryService *m_batteryService = nullptr;
    ZeppOsHeartRateService *m_heartRateService = nullptr;
    ZeppOsHttpService *m_httpService = nullptr;
    ZeppOsTimeService *m_timeService = nullptr;
    ZeppOsUserInfoService *m_userInfoService = nullptr;
    ZeppOsAgpsService *m_agpsService = nullptr;
    ZeppOsFileTransferService *m_fileTransferService = nullptr;
    ZeppOsConfigService *m_configService = nullptr;
    ZeppOsWeatherService *m_weatherService = nullptr;


    QMap<short, AbstractZeppOsService *> m_zosServiceMap;
    QSet<short> m_supportedServices;

    AbstractZeppOsOperation *m_currentZosOperation = nullptr;

    Q_SLOT void characteristicChanged(const QString &characteristic, const QByteArray &value);
    Q_SLOT void zosOperationComplete();

    CurrentWeather *m_weather = nullptr;
};


#endif // ZEPPOSDEVICE_H
