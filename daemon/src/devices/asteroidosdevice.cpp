#include "asteroidosdevice.h"
#include "asteroidmediaservice.h"
#include "asteroidnotificationservice.h"
#include "asteroidscreenshotservice.h"
#include "asteroidtimeservice.h"
#include "asteroidweatherservice.h"
#include "batteryservice.h"
#include "deviceinfoservice.h"

#include <QDir>
#include <QStandardPaths>

AsteroidOSDevice::AsteroidOSDevice(const QString &pairedName, QObject *parent) : AbstractDevice(pairedName, parent)
{
    qDebug() << Q_FUNC_INFO << pairedName;
    connect(this, &QBLEDevice::propertiesChanged, this, &AsteroidOSDevice::onPropertiesChanged, Qt::UniqueConnection);
}

Amazfish::Features AsteroidOSDevice::supportedFeatures() const
{
    return Amazfish::Feature::FEATURE_WEATHER  | Amazfish::Feature::FEATURE_ALERT | Amazfish::Feature::FEATURE_SCREENSHOT;
}

QString AsteroidOSDevice::deviceType() const
{
    return "asteroidos";
}

AbstractFirmwareInfo *AsteroidOSDevice::firmwareInfo(const QByteArray &bytes, const QString &path)
{
    qDebug() << Q_FUNC_INFO;
    return nullptr;
}

void AsteroidOSDevice::sendAlert(const Amazfish::WatchNotification &notification)
{
    qDebug() << Q_FUNC_INFO;

    AsteroidNotificationService *n = qobject_cast<AsteroidNotificationService*>(service(AsteroidNotificationService::UUID_SERVICE_NOTIFICATION));
    if (n) {
        n->sendAlert(notification);
    }

}

void AsteroidOSDevice::incomingCall(const QString &caller)
{
    qDebug() << Q_FUNC_INFO << caller;

    AsteroidNotificationService *notification = qobject_cast<AsteroidNotificationService*>(service(AsteroidNotificationService::UUID_SERVICE_NOTIFICATION));
    if (notification) {
        notification->incomingCall(caller);
    }

}

void AsteroidOSDevice::incomingCallEnded()
{
    qDebug() << Q_FUNC_INFO;

    AsteroidNotificationService *notification = qobject_cast<AsteroidNotificationService*>(service(AsteroidNotificationService::UUID_SERVICE_NOTIFICATION));
    if (notification) {
        notification->incomingCallEnded();
    }

}

void AsteroidOSDevice::onPropertiesChanged(const QString &interface, QVariantMap map, const QStringList &list)
{
    qDebug() << Q_FUNC_INFO << interface << map << list;

    if (interface == "org.bluez.Device1") {
        if (deviceProperty("ServicesResolved").toBool() ) {
            initialise();
        }
        if (map.contains("Connected")) {
            bool value = map["Connected"].toBool();

            if (!value) {
                setConnectionState("disconnected");
            } else {
                setConnectionState("connected");
            }
        }
    }

}

QBLEService *AsteroidOSDevice::drv_createService(const QString &uuid, const QString &path)
{
    if (uuid == DeviceInfoService::UUID_SERVICE_DEVICEINFO && !service(DeviceInfoService::UUID_SERVICE_DEVICEINFO)) {
        return new DeviceInfoService(path, this);
    } else if (uuid == BatteryService::UUID_SERVICE_BATTERY && !service(BatteryService::UUID_SERVICE_BATTERY)) {
        return new BatteryService(path, this);
    } else if (uuid == AsteroidTimeService::UUID_SERVICE_ASTEROID_TIME && !service(AsteroidTimeService::UUID_SERVICE_ASTEROID_TIME)) {
        return new AsteroidTimeService(path, this);
    } else if (uuid == AsteroidWeatherService::UUID_SERVICE_WEATHER && !service(AsteroidWeatherService::UUID_SERVICE_WEATHER)) {
        return new AsteroidWeatherService(path, this);
    } else if (uuid == AsteroidNotificationService::UUID_SERVICE_NOTIFICATION && !service(AsteroidNotificationService::UUID_SERVICE_NOTIFICATION)) {
        return new AsteroidNotificationService(path, this);
    } else if (uuid == AsteroidMediaService::UUID_SERVICE_MEDIA && !service(AsteroidMediaService::UUID_SERVICE_MEDIA)) {
        return new AsteroidMediaService(path, this);
    } else if (uuid == AsteroidScreenshotService::UUID_SERVICE_SCREENSHOT && !service(AsteroidScreenshotService::UUID_SERVICE_SCREENSHOT)) {
        return new AsteroidScreenshotService(path, this);
    }

    return nullptr;
}

void AsteroidOSDevice::initialise()
{
    qDebug() << Q_FUNC_INFO;
    setConnectionState("connected");
    parseServices();

    const AsteroidNotificationService *notification = qobject_cast<AsteroidNotificationService*>(service(AsteroidNotificationService::UUID_SERVICE_NOTIFICATION));
    if (notification) {
//        notification->enableNotification(AsteroidNotificationService::UUID_CHARACTERISTIC_ALERT_NOTIFICATION_EVENT);
//        connect(alert, &AlertNotificationService::serviceEvent, this, &PinetimeJFDevice::serviceEvent, Qt::UniqueConnection);
    }

    DeviceInfoService* info = qobject_cast<DeviceInfoService*>(service(DeviceInfoService::UUID_SERVICE_DEVICEINFO));
    if (info) {
        connect(info, &DeviceInfoService::informationChanged, this, &AsteroidOSDevice::informationChanged, Qt::UniqueConnection);
    }

    BatteryService *battery = qobject_cast<BatteryService*>(service(BatteryService::UUID_SERVICE_BATTERY));
    if (battery) {
        connect(battery, &BatteryService::informationChanged, this, &AsteroidOSDevice::informationChanged, Qt::UniqueConnection);
    }


    AsteroidTimeService *ats = qobject_cast<AsteroidTimeService*>(service(AsteroidTimeService::UUID_SERVICE_ASTEROID_TIME));
    if (ats) {
        ats->setCurrentTime();
    }


    AsteroidMediaService *ms = qobject_cast<AsteroidMediaService*>(service(AsteroidMediaService::UUID_SERVICE_MEDIA));
    if (ms) {
        ms->enableNotification(AsteroidMediaService::UUID_CHARACTERISTIC_MEDIA_COMMAND);
        connect(ms, &AsteroidMediaService::serviceEvent, this, &AsteroidOSDevice::serviceEvent, Qt::UniqueConnection);
    }

    AsteroidScreenshotService *screenshot = qobject_cast<AsteroidScreenshotService*>(service(AsteroidScreenshotService::UUID_SERVICE_SCREENSHOT));
    if (screenshot) {
        connect(screenshot, &AsteroidScreenshotService::screenshotReceived, this, &AsteroidOSDevice::screenshotReceived, Qt::UniqueConnection);
    }

    setConnectionState("authenticated");
}


void AsteroidOSDevice::authenticated(bool ready)
{
    qDebug() << Q_FUNC_INFO << ready;

    if (ready) {
        setConnectionState("authenticated");
    } else {
        setConnectionState("authfailed");
    }
}

void AsteroidOSDevice::refreshInformation()
{

    BatteryService *bat = qobject_cast<BatteryService*>(service(BatteryService::UUID_SERVICE_BATTERY));
    if (bat) {
        bat->refreshInformation();
    }

    DeviceInfoService* info = qobject_cast<DeviceInfoService*>(service(DeviceInfoService::UUID_SERVICE_DEVICEINFO));
    if (info) {
        info->refreshInformation();
    }
}

void AsteroidOSDevice::sendWeather(CurrentWeather *weather)
{
    AsteroidWeatherService *w = qobject_cast<AsteroidWeatherService*>(service(AsteroidWeatherService::UUID_SERVICE_WEATHER));
    if (w){
        w->sendWeather(weather);
    }
}

void AsteroidOSDevice::setMusicStatus(bool playing, const QString &title, const QString &artist, const QString &album, int duration, int position)
{
    Q_UNUSED(duration)
    Q_UNUSED(position)

    AsteroidMediaService *media = qobject_cast<AsteroidMediaService*>(service(AsteroidMediaService::UUID_SERVICE_MEDIA));
    if (media) {
        media->setStatus(playing);
        media->setAlbum(album);
        media->setTrack(title);
        media->setArtist(artist);
    }
}

void AsteroidOSDevice::serviceEvent(const QString &characteristic, uint8_t event, uint8_t data)
{
    if (characteristic == AsteroidMediaService::UUID_CHARACTERISTIC_MEDIA_COMMAND) {
        switch(event) {
            case AsteroidMediaService::EVENT_MEDIA_PREV:
                emit deviceEvent(AbstractDevice::EVENT_MUSIC_PREV);
            break;
            case AsteroidMediaService::EVENT_MEDIA_NEXT:
                emit deviceEvent(AbstractDevice::EVENT_MUSIC_NEXT);
            break;
            case AsteroidMediaService::EVENT_MEDIA_PLAY:
                emit deviceEvent(AbstractDevice::EVENT_MUSIC_PLAY);
            break;
            case AsteroidMediaService::EVENT_MEDIA_PAUSE:
                emit deviceEvent(AbstractDevice::EVENT_MUSIC_PAUSE);
            break;
            case AsteroidMediaService::EVENT_MEDIA_VOL:
        qDebug() << Q_FUNC_INFO << "Command volume" << characteristic << event << data;
                if (data < m_prevVolume) {
                    emit deviceEvent(AbstractDevice::EVENT_MUSIC_VOLDOWN);
                } else {
                    emit deviceEvent(AbstractDevice::EVENT_MUSIC_VOLUP);
                }
                m_prevVolume = data;
                AsteroidMediaService *media = qobject_cast<AsteroidMediaService*>(service(AsteroidMediaService::UUID_SERVICE_MEDIA));
                if (media) {
                    media->setVolume(data);
                }

            break;


        }
    } else {
        qDebug() << Q_FUNC_INFO << characteristic << event << data;
    }

}

QString AsteroidOSDevice::information(Amazfish::Info i) const
{
    DeviceInfoService* info = qobject_cast<DeviceInfoService*>(service(DeviceInfoService::UUID_SERVICE_DEVICEINFO));
    if (!info) {
        qWarning() << "Device info service doesn't exists";
        return QString();
    }

    switch (i) {
    case Amazfish::Info::INFO_MODEL:
        return info->modelNumber();
        break;
    case Amazfish::Info::INFO_SERIAL:
        return info->serialNumber();
        break;
    case Amazfish::Info::INFO_FW_REVISION:
        return info->fwRevision();
        break;
    case Amazfish::Info::INFO_HWVER:
        return info->hardwareRevision();
        break;
    case Amazfish::Info::INFO_MANUFACTURER:
        return info->manufacturerName();
        break;
    }
    return QString();
}

void AsteroidOSDevice::screenshotReceived(QByteArray data) {

    QString filename = "screenshot_" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".jpg";
    QDir picturelocation = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (!picturelocation.exists()) {
        // qDebug() << "Creating picture amazfish folder";
        if (!picturelocation.mkpath("")) {
            qDebug() << "Error creating amazfish picture folder!";
            return;
        }
    }

    QString fullpath = picturelocation.absolutePath() + "/" + filename;
    QFile screenshotFile(fullpath);

    // qDebug() << fullpath << data.size();

    if (!screenshotFile.open(QIODevice::WriteOnly)) {
        qWarning() << "cannot open " << fullpath;
    }

    screenshotFile.write(data);
    screenshotFile.close();

    emit message(tr("Stored %1...").arg(filename));

}

void AsteroidOSDevice::requestScreenshot() {
    qDebug() << Q_FUNC_INFO;

    AsteroidScreenshotService *screenshot = qobject_cast<AsteroidScreenshotService*>(service(AsteroidScreenshotService::UUID_SERVICE_SCREENSHOT));
    if (screenshot) {
        screenshot->requestScreenshot();
    }

}

Amazfish::DataTypes AsteroidOSDevice::supportedDataTypes() const
{
    return Amazfish::DataType::TYPE_NONE;
}
