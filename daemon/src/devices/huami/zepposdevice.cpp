#include "zepposdevice.h"
#include "batteryservice.h"

#include "amazfishconfig.h"
#include "bipfirmwareservice.h"
#include "deviceinfoservice.h"
#include "hrmservice.h"
#include "huami/zeppos/zepposagpsupdateoperation.h"
#include "huami/zeppos/zepposupdatefirmwareoperation.h"
#include "miband2service.h"
#include "mibandservice.h"
#include "zeppos/zepposactivitydetailparser.h"
#include "zeppos/zepposactivitysummaryparser.h"
#include "zeppos/zepposagpsservice.h"
#include "zeppos/zepposauthservice.h"
#include "zeppos/zepposbatteryservice.h"
#include "zeppos/zepposconfigservice.h"
#include "zeppos/zepposheartrateservice.h"
#include "zeppos/zepposhttpservice.h"
#include "zeppos/zepposnotificationservice.h"
#include "zeppos/zepposservicesservice.h"
#include "zeppos/zepposstepsservice.h"
#include "zeppos/zeppostimeservice.h"
#include "zeppos/zepposuserinfoservice.h"
#include "zeppos/zepposweatherservice.h"
#include "zepposfirmwareinfo.h"

#include <QDebug>

ZeppOSDevice::ZeppOSDevice(const QString &pairedName, QObject *parent) : HuamiDevice(pairedName, parent)
{
    qDebug() << Q_FUNC_INFO;

    m_ActivitySampleSize = 8;

    //Create all possile services

    m_servicesService = new ZeppOsServicesService(this);
    m_zosServiceMap[m_servicesService->endpoint()] = m_servicesService;

    m_authService = new ZeppOsAuthService(this);
    m_zosServiceMap[m_authService->endpoint()] = m_authService;

    m_notificationService = new ZeppOsNotificationService(this);
    m_zosServiceMap[m_notificationService->endpoint()] = m_notificationService;

    m_stepsService = new ZeppOsStepsService(this);
    m_zosServiceMap[m_stepsService->endpoint()] = m_stepsService;

    m_batteryService = new ZeppOsBatteryService(this);
    m_zosServiceMap[m_batteryService->endpoint()] = m_batteryService;

    m_heartRateService = new ZeppOsHeartRateService(this);
    m_zosServiceMap[m_heartRateService->endpoint()] = m_heartRateService;

    m_timeService = new ZeppOsTimeService(this);
    m_zosServiceMap[m_timeService->endpoint()] = m_timeService;

    m_userInfoService = new ZeppOsUserInfoService(this);
    m_zosServiceMap[m_userInfoService->endpoint()] = m_userInfoService;

    m_agpsService = new ZeppOsAgpsService(this);
    m_zosServiceMap[m_agpsService->endpoint()] = m_agpsService;

    m_fileTransferService = new ZeppOsFileTransferService(this);
    m_zosServiceMap[m_fileTransferService->endpoint()] = m_fileTransferService;

    m_configService = new ZeppOsConfigService(this);
    m_zosServiceMap[m_configService->endpoint()] = m_configService;

    m_weatherService = new ZeppOsWeatherService(this);
    m_zosServiceMap[m_weatherService->endpoint()] = m_weatherService;

    m_httpService = new ZeppOsHttpService(this);
    m_zosServiceMap[m_httpService->endpoint()] = m_httpService;
}

QString ZeppOSDevice::deviceType() const
{
    return "amazfitbalance";
}

Amazfish::Features ZeppOSDevice::supportedFeatures() const
{
    return Amazfish::Feature::FEATURE_HRM |
            Amazfish::Feature::FEATURE_WEATHER |
            Amazfish::Feature::FEATURE_ACTIVITY |
            Amazfish::Feature::FEATURE_STEPS |
            Amazfish::Feature::FEATURE_ALARMS |
            Amazfish::Feature::FEATURE_ALERT |
            Amazfish::Feature::FEATURE_EVENT_REMINDER |
            Amazfish::Feature::FEATURE_MUSIC_CONTROL |
            Amazfish::Feature::FEATURE_BUTTON_ACTION |
            Amazfish::Feature::FEATURE_FILE_INSTALL;
}

Amazfish::DataTypes ZeppOSDevice::supportedDataTypes() const
{
    return Amazfish::DataType::TYPE_ACTIVITY
        | Amazfish::DataType::TYPE_GPS_TRACK
        | Amazfish::DataType::TYPE_HEART_RATE
        | Amazfish::DataType::TYPE_PAI
        | Amazfish::DataType::TYPE_SPO2
        | Amazfish::DataType::TYPE_STRESS
        | Amazfish::DataType::TYPE_HRV
        | Amazfish::DataType::TYPE_TEMPERATURE
        | Amazfish::DataType::TYPE_SLEEP;
}

bool ZeppOSDevice::isZeppOs()
{
    return true;
}

void ZeppOSDevice::sendAlert(const Amazfish::WatchNotification &notification)
{
    qDebug() << Q_FUNC_INFO;
    if (m_notificationService) {
        m_notificationService->sendAlert(notification);
    }
}

void ZeppOSDevice::incomingCall(const QString &caller)
{
    qDebug() << Q_FUNC_INFO;
    if (m_notificationService) {
        m_notificationService->incomingCall(caller);
    }
}

void ZeppOSDevice::incomingCallEnded()
{
    qDebug() << Q_FUNC_INFO;
}

void ZeppOSDevice::requestManualHeartrate() const
{
    if (m_heartRateService) {
        m_heartRateService->enableRealtimeHeartRateMeasurement(true, true);
    }
}

void ZeppOSDevice::applyDeviceSetting(Amazfish::Settings s)
{
    qDebug() << Q_FUNC_INFO << s;

    switch(s) {
    case Amazfish::Settings::SETTING_USER_PROFILE:
    case Amazfish::Settings::SETTING_DEVICE_LANGUAGE:
        if (m_userInfoService) {
            m_userInfoService->setUserInfo();
        }
        break;
    case Amazfish::Settings::SETTING_USER_ALL_DAY_HRM:
        if (m_configService) {
            auto interval = AmazfishConfig::instance()->profileAllDayHRM();
            m_configService->setAllDayHeartRateInterval(interval);
        }
        break;
    case Amazfish::Settings::SETTING_USER_HRM_SLEEP_DETECTION:
        if (m_configService) {
            m_configService->setSleepHeartRateDetection(AmazfishConfig::instance()->profileHRMSleepSupport());
        }
        break;
    case Amazfish::Settings::SETTING_USER_GOAL:
        if (m_configService) {
            m_configService->setFitnessGoalSteps(AmazfishConfig::instance()->profileFitnessGoal());
        }
        break;
    case Amazfish::Settings::SETTING_USER_ALERT_GOAL:
    case Amazfish::Settings::SETTING_USER_DISPLAY_ON_LIFT:
    case Amazfish::Settings::SETTING_ALARMS:
    case Amazfish::Settings::SETTING_DEVICE_DISPLAY_ITEMS:
    case Amazfish::Settings::SETTING_DEVICE_DATE:
    case Amazfish::Settings::SETTING_DEVICE_TIME:
    case Amazfish::Settings::SETTING_DEVICE_UNIT:
    case Amazfish::Settings::SETTING_DISCONNECT_NOTIFICATION:
    case Amazfish::Settings::SETTING_DEVICE_REALTIME_HRM_MEASUREMENT:
        qDebug() << "Setting not implemented";
        break;
    }
}

void ZeppOSDevice::sendWeather(CurrentWeather* weather)
{
    if (m_supportedServices.end() != m_supportedServices.find(m_weatherService->endpoint())) {
        m_weatherService->sendWeather(weather);
    }
}

void ZeppOSDevice::writeToChunked2021(short endpoint, QByteArray data, bool encryptIgnored)
{
    if (m_encoder) {
        m_encoder->write(endpoint, data, true, encryptIgnored);
    }
}

AbstractZeppOsService *ZeppOSDevice::zosService(short endpoint) const
{
    if (m_zosServiceMap.contains(endpoint)) {
        qDebug() << "Found matching service";
        return m_zosServiceMap[endpoint];
    }
    return nullptr;
}

void ZeppOSDevice::addSupportedService(short endpoint, bool encryted)
{
    qDebug() << Q_FUNC_INFO << endpoint << encryted;
    m_supportedServices.insert(endpoint);
}

void ZeppOSDevice::handle2021Payload(short type, const QByteArray &data)
{
    qDebug() << Q_FUNC_INFO << type;

    if (data.isEmpty()) {
        qDebug() << "Empty payload for " << type;
        return;
    }

    AbstractZeppOsService *service = zosService(type);
    if (service) {
        qDebug() << "Found service " << service->name();
        service->handlePayload(data);
        return;
    }
}

void ZeppOSDevice::authenticated(bool ready)
{
    qDebug() << Q_FUNC_INFO << ready;


    if (ready) {
        m_servicesService->requestServices();
    } else {
        setConnectionState("authfailed");
    }
}

void ZeppOSDevice::ready()
{
    setConnectionState("authenticated");
    if (m_supportedServices.end() != m_supportedServices.find(m_timeService->endpoint())) {
        m_timeService->setTime();
    } else {
        MiBandService *mi = qobject_cast<MiBandService*>(service(MiBandService::UUID_SERVICE_MIBAND));
        if (mi) {
            mi->setCurrentTime();
        }
    }

    m_stepsService->enableRealtimeSteps(true);

    for (AbstractZeppOsService *service : std::as_const(m_zosServiceMap)) {
        if (m_supportedServices.contains(service->endpoint())) {
            // Only initialize supported services
            service->initialize();
        }
    }
}

bool ZeppOSDevice::operationRunning()
{
    bool classicOperationRunning = AbstractDevice::operationRunning();

    qDebug() << Q_FUNC_INFO << (classicOperationRunning || m_currentZosOperation || m_fetcher->busy());
    return classicOperationRunning || m_currentZosOperation || m_fetcher->busy();
}

void ZeppOSDevice::setEncryptionParameters(int encryptedSequenceNumber, QByteArray sharedSessionKey)
{
    m_encoder->setEncryptionParameters(encryptedSequenceNumber, sharedSessionKey);
    m_decoder->setEncryptionParameters(sharedSessionKey);
}

AbstractActivitySummaryParser *ZeppOSDevice::activitySummaryParser() const
{
    return new ZeppOsActivitySummaryParser();
}

AbstractActivityDetailParser *ZeppOSDevice::activityDetailParser() const
{
    return new ZeppOsActivityDetailParser();
}

void ZeppOSDevice::fileUploadFinish(bool success)
{
    qDebug() << Q_FUNC_INFO << success;
}

void ZeppOSDevice::fileUploadProgress(int progress)
{
    qDebug() << Q_FUNC_INFO << progress;
}

void ZeppOSDevice::fileDownloadFinish(const QString &url, const QString &filename, const QByteArray &data)
{
    qDebug() << Q_FUNC_INFO << url << filename;
}

QBLEService *ZeppOSDevice::drv_createService(const QString &uuid, const QString &path)
{
    qDebug() << Q_FUNC_INFO << uuid;
    if (uuid == BatteryService::UUID_SERVICE_BATTERY && !service(BatteryService::UUID_SERVICE_BATTERY)) {
        return new BatteryService(path, this);
    } else {
        return HuamiDevice::drv_createService(uuid, path);
    }
}

void ZeppOSDevice::characteristicChanged(const QString &characteristic, const QByteArray &value)
{
    qDebug() << Q_FUNC_INFO << characteristic << value.toHex();

    if (characteristic == HRMService::UUID_CHARACTERISTIC_HRM_MEASUREMENT) {
        m_heartRateService->handleHeartRate(value);
    } else if (characteristic == MiBandService::UUID_CHARACTERISTIC_MIBAND_BATTERY_INFO) {
        m_batteryService->handlePayload(value);
    } else if (characteristic == BipFirmwareService::UUID_CHARACTERISTIC_ZEPP_OS_FILE_TRANSFER_V3_SEND) {
        m_fileTransferService->characteristicChanged(characteristic, value);
    } else if (characteristic == BipFirmwareService::UUID_CHARACTERISTIC_ZEPP_OS_FILE_TRANSFER_V3_RECEIVE) {
        m_fileTransferService->characteristicChanged(characteristic, value);
    } else {
        HuamiDevice::characteristicChanged(characteristic, value);
    }
}

void ZeppOSDevice::zosOperationComplete()
{
    if (m_currentZosOperation) {
        qDebug() << "Deleting current operation";
        delete m_currentZosOperation;
        m_currentZosOperation = nullptr;
    }
}

void ZeppOSDevice::initialise()
{
    qDebug() << Q_FUNC_INFO;
    parseServices();

    MiBandService *mi = qobject_cast<MiBandService*>(service(MiBandService::UUID_SERVICE_MIBAND));
    if (mi) {
        mi->enableNotification(MiBandService::UUID_CHARACTERISTIC_MIBAND_2021_CHUNKED_CHAR_READ);
        mi->enableNotification(MiBandService::UUID_CHARACTERISTIC_MIBAND_CHUNKED_TRANSFER);

        m_encoder = new Huami2021ChunkedEncoder(mi->characteristic(MiBandService::UUID_CHARACTERISTIC_MIBAND_2021_CHUNKED_CHAR_WRITE), true);
        m_decoder = new Huami2021ChunkedDecoder(this, true);

        mi->setHuami2021ChunkedDecoder(m_decoder);

        connect(mi, &MiBandService::message, this, &HuamiDevice::message, Qt::UniqueConnection);
        connect(mi, &MiBandService::buttonPressed, this, &ZeppOSDevice::handleButtonPressed, Qt::UniqueConnection);
        connect(mi, &MiBandService::informationChanged, this, &HuamiDevice::informationChanged, Qt::UniqueConnection);
        connect(mi, &MiBandService::serviceEvent, this, &ZeppOSDevice::serviceEvent, Qt::UniqueConnection);
        connect(mi, &QBLEService::characteristicChanged, this, &ZeppOSDevice::characteristicChanged, Qt::UniqueConnection);

        m_authService->startAuthentication();
    }

    MiBand2Service *mi2 = qobject_cast<MiBand2Service*>(service(MiBand2Service::UUID_SERVICE_MIBAND2));
    if (mi2) {
        qDebug() << "Got MiBand2 service";
        connect(mi2, &MiBand2Service::authenticated, this, &HuamiDevice::authenticated, Qt::UniqueConnection);

        mi2->enableNotification(MiBand2Service::UUID_CHARACTERISITIC_MIBAND2_AUTH);
    }

    BipFirmwareService *fw = qobject_cast<BipFirmwareService*>(service(BipFirmwareService::UUID_SERVICE_FIRMWARE));
    if (fw) {
        connect(fw, &BipFirmwareService::message, this, &HuamiDevice::message, Qt::UniqueConnection);
        connect(fw, &AbstractOperationService::operationRunningChanged, this, &AbstractDevice::operationRunningChanged, Qt::UniqueConnection);
        connect(fw, &QBLEService::characteristicChanged, this, &ZeppOSDevice::characteristicChanged, Qt::UniqueConnection);
    }

    DeviceInfoService *info = qobject_cast<DeviceInfoService*>(service(DeviceInfoService::UUID_SERVICE_DEVICEINFO));
    if (info) {
        connect(info, &DeviceInfoService::informationChanged, this, &HuamiDevice::informationChanged, Qt::UniqueConnection);
    }

    HRMService *hrm = qobject_cast<HRMService*>(service(HRMService::UUID_SERVICE_HRM));
    if (hrm) {
        connect(hrm, &HRMService::informationChanged, this, &HuamiDevice::informationChanged, Qt::UniqueConnection);
        connect(hrm, &QBLEService::characteristicChanged, this, &ZeppOSDevice::characteristicChanged, Qt::UniqueConnection);
    }
}

AbstractFirmwareInfo *ZeppOSDevice::firmwareInfo(const QByteArray &bytes, const QString &path)
{
    return new ZeppOSFirmwareInfo(bytes, path);
}

void ZeppOSDevice::prepareFirmwareDownload(const AbstractFirmwareInfo *info)
{
    qDebug() << Q_FUNC_INFO << info->type();

    if (!info) {
        return;
    }

    if (operationRunning()) {
        emit message(tr("An operation is currently running, please try later"));
        return;
    }

    if (info->type() == HuamiFirmwareInfo::GPS_UIHH) {
        ZeppOsAgpsService *agps = dynamic_cast<ZeppOsAgpsService*>(zosService(m_agpsService->endpoint())); //Ensure we have an agps service
        if (!agps) {
            qDebug() << "No AGPS service";
            return;
        }

        m_currentZosOperation = new ZeppOsAgpsUpdateOperation(this, info->bytes(), agps, m_fileTransferService);
        connect(m_currentZosOperation, &AbstractZeppOsOperation::operationComplete, this, &ZeppOSDevice::zosOperationComplete, Qt::UniqueConnection);
        emit operationRunningChanged();

    } else if (info->type() == AbstractFirmwareInfo::Watchface) {
        BipFirmwareService* fw = qobject_cast<BipFirmwareService*>(service(BipFirmwareService::UUID_SERVICE_FIRMWARE));
        MiBandService* mi = qobject_cast<MiBandService*>(service(MiBandService::UUID_SERVICE_MIBAND));
        if (!fw || !mi) {
            qDebug() << "No firmware service";
            return;
        }

        ZeppOsUpdateFirmwareOperation* operation = new ZeppOsUpdateFirmwareOperation(info, fw, mi, this);
        if (fw->registerOperation(operation)) {
            emit operationRunningChanged();
        } else {
            delete operation;
        }
    }
}

void ZeppOSDevice::startDownload()
{
    qDebug() << Q_FUNC_INFO;

    if (m_currentZosOperation) {
        m_currentZosOperation->perform();
    } else {
        HuamiDevice::startDownload();
    }
}
