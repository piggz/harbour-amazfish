#include "banglejsdevice.h"
#include "batteryservice.h"
#include "uartservice.h"
#include "deviceinfoservice.h"
#include "amazfishconfig.h"
#include "activitysample.h"
#include "bangleacttrkrecord.h"
#include "activitysummary.h"
#include <algorithm>
#include <QtNetwork>

#include "database.h"

#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
#define endl Qt::endl
#endif

BangleJSDevice::BangleJSDevice(const QString &pairedName, QObject *parent) : AbstractDevice(pairedName, parent)
{
    qDebug() << Q_FUNC_INFO << pairedName;
    connect(this, &QBLEDevice::propertiesChanged, this, &BangleJSDevice::onPropertiesChanged, Qt::UniqueConnection);

    m_manager = new QNetworkAccessManager(this);

    m_appInstaller = new BangleAppInstaller(m_manager, this);
    connect(m_appInstaller, &BangleAppInstaller::send, this, [this](const QByteArray& line) {
        UARTService* uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
        if (uart) {
            uart->tx(line);
        }
    });
    connect(m_appInstaller, &BangleAppInstaller::progress, this, &AbstractDevice::downloadProgress);
    connect(m_appInstaller, &BangleAppInstaller::finished, this, [this](bool ok, const QString& text) {
        Q_UNUSED(ok);
        emit message(text);
        setOperationRunning(false);
        if (m_firmwareRunning) {
            m_firmwareRunning = false;
            return;
        }
        // load() restarts the JavaScript on the watch and loses a command sent after it
        m_loadAfterAppList = true;
        requestInstalledApps();
    });
}

Amazfish::Features BangleJSDevice::supportedFeatures() const
{

    return Amazfish::Feature::FEATURE_NONE
        | Amazfish::Feature::FEATURE_HRM
        | Amazfish::Feature::FEATURE_WEATHER
        | Amazfish::Feature::FEATURE_ACTIVITY
        | Amazfish::Feature::FEATURE_STEPS
        | Amazfish::Feature::FEATURE_ALARMS
        | Amazfish::Feature::FEATURE_ALERT
        | Amazfish::Feature::FEATURE_EVENT_REMINDER
        | Amazfish::Feature::FEATURE_MUSIC_CONTROL
        // | Amazfish::Feature::FEATURE_BUTTON_ACTION
        | Amazfish::Feature::FEATURE_SCREENSHOT
        // | Amazfish::Feature::FEATURE_FILE_INSTALL
        ;
}

Amazfish::DataTypes BangleJSDevice::supportedDataTypes() const
{
    return Amazfish::DataType::TYPE_NONE
        // | Amazfish::DataType::TYPE_DEBUGLOG
        | Amazfish::DataType::TYPE_ACTIVITY
        | Amazfish::DataType::TYPE_GPS_TRACK
        // | Amazfish::DataType::TYPE_STRESS
        // | Amazfish::DataType::TYPE_SPO2
        // | Amazfish::DataType::TYPE_PAI
        | Amazfish::DataType::TYPE_HEART_RATE
        // | Amazfish::DataType::TYPE_SLEEP_RESPIRATORY_RATE
        // | Amazfish::DataType::TYPE_TEMPERATURE
        | Amazfish::DataType::TYPE_SLEEP
        // | Amazfish::DataType::TYPE_HUAMI_STATISTICS
        | Amazfish::DataType::TYPE_HRV
        ;
}

QString BangleJSDevice::deviceType() const
{
    return "banglejs";
}

void BangleJSDevice::abortOperations()
{
    qDebug() << Q_FUNC_INFO;
    m_eventlist.reset();
    m_pendingDataTypes = {};
    setOperationRunning(false);
}

bool BangleJSDevice::operationRunning()
{
    return m_operationRunning;
}

void BangleJSDevice::setOperationRunning(bool running)
{
    m_operationRunning = running;
    emit operationRunningChanged();

    if (!running && m_pendingDataTypes) {
        Amazfish::DataTypes pending = m_pendingDataTypes;
        m_pendingDataTypes = {};
        fetchData(pending);
    }
}

QString BangleJSDevice::alertIcon(const QString &appname) const {
    auto it = AppToIconMap.find(appname);
    if (it != AppToIconMap.end()) {
        return it->second;
    }
    return appname;
}

void BangleJSDevice::sendAlert(const Amazfish::WatchNotification &notification)
{
    qDebug() << Q_FUNC_INFO;

    UARTService *uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (!uart){
        return;
    }

    //For mails, there is a double notification which is empty except for sender
    if(notification.body.isEmpty() && notification.summary.isEmpty())
    {
        return;
    }

    QJsonObject o;
    o.insert("t", "notify");
    o.insert("id", notification.id); // id is necessary for some apps like
                                     // messageui, and should be unique
    o.insert("src", alertIcon(notification.appId));
    o.insert("title", notification.summary.left(80)); // the Messages app shows title and body, not subject
    o.insert("body", notification.body.left(400));
    o.insert("sender", notification.appName.left(40));
    o.insert("tel", "");
    uart->txJson(o);
}

void BangleJSDevice::incomingCall(const QString &caller)
{
    qDebug() << Q_FUNC_INFO;

    UARTService *uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (!uart){
        return;
    }

    QJsonObject o;
    o.insert("t", "call");
    o.insert("cmd", "incoming");
    o.insert("name", caller);
    o.insert("number", "");
    uart->txJson(o);
}

void BangleJSDevice::incomingCallEnded()
{
    qDebug() << Q_FUNC_INFO;

    UARTService *uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (!uart){
        return;
    }

    QJsonObject o;
    o.insert("t", "call");
    o.insert("cmd", "end");
    o.insert("name", "");
    o.insert("number", "");
    uart->txJson(o);
}

QBLEService *BangleJSDevice::drv_createService(const QString &uuid, const QString &path)
{
    if (uuid == UARTService::UUID_SERVICE_UART && !service(UARTService::UUID_SERVICE_UART)) {
        return new UARTService(path, this);
    } else if (uuid == BatteryService::UUID_SERVICE_BATTERY && !service(BatteryService::UUID_SERVICE_BATTERY)) {
        return new BatteryService(path, this);
    } else if (uuid == DeviceInfoService::UUID_SERVICE_DEVICEINFO  && !service(DeviceInfoService::UUID_SERVICE_DEVICEINFO)) {
        return new DeviceInfoService(path, this);
    }

    return nullptr;
}

void BangleJSDevice::initialise()
{
    qDebug() << Q_FUNC_INFO;
    setConnectionState("connected");
    parseServices();

    UARTService *uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (uart){
        connect(uart, &UARTService::message, this, &BangleJSDevice::message, Qt::UniqueConnection);
        connect(uart, &UARTService::jsonRx, this, &BangleJSDevice::handleRxJson, Qt::UniqueConnection);
        connect(uart, &UARTService::screenshotRx, this, &BangleJSDevice::screenshotReceived, Qt::UniqueConnection);

        uart->enableNotification(UARTService::UUID_CHARACTERISTIC_UART_RX);
        uart->reset();
        uart->tx(QByteArray(1, 0x03)); //Clear line)
    }

    BatteryService *battery = qobject_cast<BatteryService*>(service(BatteryService::UUID_SERVICE_BATTERY));
    if (battery) {
        connect(battery, &BatteryService::informationChanged, this, &BangleJSDevice::informationChanged, Qt::UniqueConnection);
    }

    DeviceInfoService *info = qobject_cast<DeviceInfoService*>(service(DeviceInfoService::UUID_SERVICE_DEVICEINFO));
    if (info) {
        connect(info, &DeviceInfoService::informationChanged, this, &BangleJSDevice::informationChanged, Qt::UniqueConnection);
    }

    setConnectionState("authenticated");

    setTime();
    setAlarms();

    m_steps = Database::stepsOnDay(QDate::currentDate());
    m_stepsDay = QDate::currentDate();
    emit informationChanged(Amazfish::Info::INFO_STEPS, QString::number(m_steps));
}

void BangleJSDevice::setTime() {
    UARTService *uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (!uart){
        return;
    }

    qint64 ts;

    QDateTime now = QDateTime::currentDateTime();
    QTimeZone timeZone = QTimeZone::systemTimeZone();
#if QT_VERSION >= QT_VERSION_CHECK(5, 8, 0)
    ts = now.currentSecsSinceEpoch();
#else
    ts = now.currentDateTime().toTime_t();
#endif

    // Get the offset in seconds and convert to hours
    int offsetSeconds = timeZone.offsetFromUtc(now);
    double offsetHours = offsetSeconds / 3600.0;

    QString cmd = QString("setTime(%1);E.setTimeZone(%2);(s=>s&&(s.timezone=%2,require('Storage').write('setting.json',s)))(require('Storage').readJSON('setting.json',1));").arg(ts).arg(offsetHours);

    uart->tx(QByteArray(1, 0x10) + cmd.toUtf8() + "\n");
}

void BangleJSDevice::onPropertiesChanged(QString interface, QVariantMap map, QStringList list)
{
    qDebug() << Q_FUNC_INFO << interface << map << list;

    if (interface == "org.bluez.Device1") {
        const bool resolved = deviceProperty("ServicesResolved").toBool();
        if (resolved && !m_initialised) { // bluez repeats Device1 properties, initialise once per connection
            m_initialised = true;
            initialise();
        } else if (!resolved) {
            m_initialised = false;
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

void BangleJSDevice::authenticated(bool ready)
{
    qDebug() << Q_FUNC_INFO << ready;

    if (ready) {
        setConnectionState("authenticated");
    } else {
        setConnectionState("authfailed");
    }
}

AbstractFirmwareInfo *BangleJSDevice::firmwareInfo(const QByteArray &bytes, const QString &path)
{
    qDebug() << Q_FUNC_INFO;
    // DeviceInterface has just deleted the app chosen before.
    m_appInfo = nullptr;
    m_firmwareInfo = nullptr;
    if (bytes.startsWith("PK\x03\x04")) {
        return new BangleFirmwareInfo(bytes, path);
    }
    return new BangleAppInfo(bytes, path);
}

QVariantMap BangleJSDevice::settingsPages() const
{
    QVariantMap m;
    m[tr("App store")] = "BangleAppStorePage.qml";
    return m;
}

// The watch answers with {t:"appList", apps:[{id, version, files, data}]}, read from the <id>.info files
void BangleJSDevice::requestInstalledApps()
{
    UARTService* uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (!uart || connectionState() != "authenticated") {
        return;
    }
    uart->tx("\x10"
             "Bluetooth.println(JSON.stringify({t:\"appList\",apps:require(\"Storage\").list(/\\.info$/)"
             ".map(f=>{var a=require(\"Storage\").readJSON(f,1)||{};"
             "return {id:a.id,name:a.name,version:a.version,files:a.files,data:a.data};})}))\n");
}

void BangleJSDevice::navigationRunning(bool running)
{
    qDebug() << Q_FUNC_INFO;

}

void BangleJSDevice::navigationNarrative(const QString &flag, const QString &narrative, const QString &manDist, int progress)
{
    qDebug() << Q_FUNC_INFO;
}

void BangleJSDevice::fetchData(Amazfish::DataTypes dataTypes)
{
    if (dataTypes & Amazfish::DataType::TYPE_ACTIVITY) {
        if (m_operationRunning) {
            qDebug() << "Operation is running, activity download queued";
            m_pendingDataTypes |= Amazfish::DataType::TYPE_ACTIVITY;
        } else {
            downloadActivityData();
        }
    }

    if (dataTypes & Amazfish::DataType::TYPE_GPS_TRACK) {
        if (m_operationRunning) {
            qDebug() << "Operation is running, sports download queued";
            m_pendingDataTypes |= Amazfish::DataType::TYPE_GPS_TRACK;
        } else {
            downloadSportsData();
        }
    }
}

void BangleJSDevice::downloadActivityData() {
    qDebug() << Q_FUNC_INFO;
    if (m_operationRunning) {
        qDebug() << "Operation is running";
        return;
    }
    UARTService *uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (!uart) {
        return;
    }

    qlonglong ls = AmazfishConfig::instance()->value("device/lastactivitysyncmillis").toLongLong();
    if (ls > 0) {
        ls += 1; // the watch sends records with ts >= ls, the record at ls is already stored
    }

    m_samples.clear();
    emit message(tr("Downloading activity data"));
    setOperationRunning(true);
    QJsonObject o;
    o.insert("t", "actfetch");
    o.insert("ts", ls);
    uart->txJson(o);
}

void BangleJSDevice::downloadSportsData() {
    qDebug() << Q_FUNC_INFO;
    if (m_operationRunning) {
        qDebug() << "Operation is running";
        return;
    }
    UARTService *uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (!uart) {
        return;
    }

    emit message(tr("Downloading sports data"));
    setOperationRunning(true);
    QJsonObject o;
    o.insert("t", "listRecs");
    uart->txJson(o);
}

void BangleJSDevice::fetchActivityRec(const QString& id) {
    qDebug() << Q_FUNC_INFO << id;
    UARTService *uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (!uart) {
        return;
    }
    QJsonObject o;
    o.insert("t", "fetchRec");
    o.insert("id", id);
    uart->txJson(o);
}

void BangleJSDevice::sendWeather(CurrentWeather *weather)
{
    UARTService *uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (uart){
        QJsonObject o;
        // t:"weather",
        // temp,hi,lo,hum,rain,uv,code,txt,wind,wdir,loc
        // weather report (current temp, days highest temp, days lowest temp, current humidity, rain/precip probability, UV Index, current condition code, current condition text, wind speed, wind direction)

        o.insert("t", "weather");
        o.insert("v", 1);
        o.insert("temp", weather->temperature());
        o.insert("hi", weather->maxTemperature());
        o.insert("lo", weather->minTemperature());
        o.insert("hum", weather->humidity());
        if (weather->forecastCount() > 0) {
            o.insert("rain", 100*weather->forecast(0).precipProbability());
        }
        // uv // Math.round(weatherSpec.getUvIndex() *10)/10);
        o.insert("code", weather->weatherCode());
        o.insert("txt", weather->description());
        o.insert("wind", weather->windSpeed() * 3.6); // m/s to km/h
        o.insert("wdir", weather->windDeg());
        o.insert("loc", weather->city()->name());


        uart->txJson(o);
    }
}

void BangleJSDevice::setMusicStatus(bool playing, const QString &title, const QString &artist, const QString &album, int duration, int position)
{
    qDebug() << Q_FUNC_INFO;

    UARTService *uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (!uart){
        return;
    }

    QJsonObject o;
    o.insert("t", "musicinfo");
    o.insert("artist", artist);
    o.insert("album", album);
    o.insert("track", title);
    o.insert("dur", duration);
    o.insert("c", 0);
    o.insert("n", 0);
    uart->txJson(o);

    QJsonObject p;
    p.insert("t", "musicstate");
    p.insert("state", playing? "play" : "pause");
    p.insert("position", position);
    p.insert("shuffle", 0);
    p.insert("repeat", 0);
    uart->txJson(p);

}

void BangleJSDevice::prepareFirmwareDownload(const AbstractFirmwareInfo *info)
{
    qDebug() << Q_FUNC_INFO;
    m_appInfo = dynamic_cast<const BangleAppInfo*>(info);
    m_firmwareInfo = dynamic_cast<const BangleFirmwareInfo*>(info);
}

void BangleJSDevice::startDownload()
{
    qDebug() << Q_FUNC_INFO;
    if (m_operationRunning) {
        emit message(tr("An operation is currently running, please try later"));
        return;
    }
    if (m_firmwareInfo && m_firmwareInfo->type() == AbstractFirmwareInfo::Firmware) {
        setOperationRunning(true);
        m_firmwareRunning = true;
        m_appInstaller->startFirmware(m_firmwareInfo->storageContents());
        return;
    }
    if (!m_appInfo || m_appInfo->type() != AbstractFirmwareInfo::BangleApp) {
        emit message(tr("No app selected"));
        return;
    }
    setOperationRunning(true);
    if (m_appInfo->uninstall()) {
        m_appInstaller->startUninstall(m_appInfo->app());
    } else {
        m_appInstaller->start(m_appInfo->app(), m_appInfo->baseUrl(), m_appInfo->filesToRemove());
    }
}

void BangleJSDevice::requestScreenshot()
{
    qDebug() << Q_FUNC_INFO;
    UARTService* uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (!uart) {
        return;
    }
    // The watch answers with one line "data:image/bmp;base64,...", like for Gadgetbridge
    uart->tx("\x10g.dump()\n");
}

void BangleJSDevice::screenshotReceived(const QByteArray& bmp)
{
    QString filename = "screenshot_" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".bmp";
    QDir pictures(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
    if (!pictures.mkpath(".")) {
        qWarning() << "Cannot create" << pictures.absolutePath();
        return;
    }

    QFile file(pictures.absoluteFilePath(filename));
    if (!file.open(QIODevice::WriteOnly)) {
        qWarning() << "Cannot open" << file.fileName();
        return;
    }
    file.write(bmp);
    file.close();
    qDebug() << Q_FUNC_INFO << file.fileName() << bmp.size();

    emit message(tr("Stored %1...").arg(filename));
}

void BangleJSDevice::refreshInformation()
{
    qDebug() << Q_FUNC_INFO;
    DeviceInfoService *info = qobject_cast<DeviceInfoService*>(service(DeviceInfoService::UUID_SERVICE_DEVICEINFO));
    if (info) {
        info->refreshInformation();
    }

    BatteryService *bat = qobject_cast<BatteryService*>(service(BatteryService::UUID_SERVICE_BATTERY));
    if (bat) {
        bat->refreshInformation();
    } else {
        emit informationChanged(Amazfish::Info::INFO_BATTERY, QString::number(m_infoBatteryLevel));
    }

    requestInstalledApps();
}

QString BangleJSDevice::information(Amazfish::Info i) const
{
    qDebug() << Q_FUNC_INFO << i;

    switch (i) {
    case Amazfish::Info::INFO_BATTERY:
        return QString::number(m_infoBatteryLevel);
    case Amazfish::Info::INFO_SWVER:
        return m_firmwareVersion;
    case Amazfish::Info::INFO_HWVER:
        return m_hardwareVersion;
    case Amazfish::Info::INFO_STEPS:
        return QString::number(m_steps);
    case Amazfish::Info::INFO_HEARTRATE:
        return QString::number(m_heartrate);
    case Amazfish::Info::INFO_INSTALLED_APPS:
        return m_installedApps;
    default:
        break;
    }

    return QString();
}

void BangleJSDevice::serviceEvent(uint8_t event)
{
    qDebug() << Q_FUNC_INFO;

}

void BangleJSDevice::handleRxJson(const QJsonObject &json)
{
    qDebug() << Q_FUNC_INFO << json;

    QString t = json.value("t").toString();
    if (t == "appAck") {
        m_appInstaller->acknowledged(json.value("n").toInt());
    } else if (t == "appError") {
        m_appInstaller->watchError(json.value("msg").toString());
    } else if (t == "appList") {
        m_installedApps = QJsonDocument(json.value("apps").toArray()).toJson(QJsonDocument::Compact);
        emit informationChanged(Amazfish::Info::INFO_INSTALLED_APPS, m_installedApps);
        if (m_loadAfterAppList) {
            m_loadAfterAppList = false;
            UARTService* uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
            if (uart) {
                uart->tx("\x10load()\n");
            }
        }
    } else if (t == "info") {
        emit message(json.value("msg").toString());
    } else if (t == "warn") {
        emit message(json.value("msg").toString());
    } else if (t == "error") {
        emit message(json.value("msg").toString());
    } else if (t == "ver") {
        if (json.keys().contains("fw")) {
            m_firmwareVersion = json.value("fw").toString();
        }
        if (json.keys().contains("fw1")) {
            m_firmwareVersion = json.value("fw1").toString();
        }
        if (json.keys().contains("fw2")) {
            m_firmwareVersion = json.value("fw2").toString();
        }
        emit informationChanged(Amazfish::Info::INFO_SWVER, m_firmwareVersion);

        if (json.keys().contains("hw")) {
            m_hardwareVersion = QString::number(json.value("hw").toInt());
        }
        emit informationChanged(Amazfish::Info::INFO_HWVER, m_hardwareVersion);

    } else if (t == "status") {
        m_infoBatteryLevel = json.value("bat").toInt();
        // json.value("volt").toDouble()
        // json.value("chg").toInt()
        emit informationChanged(Amazfish::Info::INFO_BATTERY, QString::number(m_infoBatteryLevel));
    } else if (t == "findPhone") {
        bool running = json.value("n").toBool();
        qDebug() << "findPhone" << running;
        if (running) {
            emit deviceEvent(AbstractDevice::EVENT_FIND_PHONE);
        } else {
            emit deviceEvent(AbstractDevice::EVENT_CANCEL_FIND_PHONE);

        }

    } else if (t == "force_calendar_sync") {

        QList<int> deviceIds;
        const QJsonArray ids = json.value("ids").toArray();
        for (const QJsonValue& v : ids) {
            deviceIds.append(v.toInt());
        }
        qDebug() << "Calendar IDs from device:" << deviceIds;
        syncCalendarWithDeviceIds(deviceIds);

    } else if (t == "weather") { // the weather app asks for an update
        emit deviceEvent(AbstractDevice::EVENT_WEATHER_REQUEST);
    } else if (t == "music") {
        QString music_action = json.value("n").toString();

        if (music_action == "play") {
            emit deviceEvent(AbstractDevice::EVENT_MUSIC_PLAY);
        } else if (music_action == "pause") {
            emit deviceEvent(AbstractDevice::EVENT_MUSIC_PAUSE);
        } else if (music_action == "playpause") {
            emit deviceEvent(AbstractDevice::EVENT_MUSIC_PLAYPAUSE);
        } else if (music_action == "next") {
            emit deviceEvent(AbstractDevice::EVENT_MUSIC_NEXT);
        } else if (music_action == "previous") {
            emit deviceEvent(AbstractDevice::EVENT_MUSIC_PREV);
        } else if (music_action == "volumeup") {
            emit deviceEvent(AbstractDevice::EVENT_MUSIC_VOLUP);
        } else if (music_action == "volumedown") {
            emit deviceEvent(AbstractDevice::EVENT_MUSIC_VOLDOWN);
        }

//            emit deviceEvent(AbstractDevice::EVENT_APP_MUSIC);

    } else if (t == "call") { // answer from the call screen on the watch
        QString answer = json.value("n").toString();
        if (answer == "ACCEPT") {
            emit deviceEvent(AbstractDevice::EVENT_ANSWER_CALL);
        } else if (answer == "REJECT") {
            emit deviceEvent(AbstractDevice::EVENT_DECLINE_CALL);
        }
//    } else if (t == "notify") {
    } else if (t == "actfetch") {
        int sample_count = json.value("count").toInt();
        QString fetch_state = json.value("state").toString();
        if (fetch_state == "end") {
            if ((sample_count > 0) && (m_samples.count() > 0)) {
                QDateTime lastItemDateTime = m_samples.last().datetime(); // grab timestamp before m_samples.clear()
                if (saveActivitySamples()) {
                    AmazfishConfig::instance()->setValue("device/lastactivitysyncmillis", lastItemDateTime.toMSecsSinceEpoch());
                    m_steps = Database::stepsOnDay(QDate::currentDate());
                    m_stepsDay = QDate::currentDate();
                    emit informationChanged(Amazfish::Info::INFO_STEPS, QString::number(m_steps));
                }
            }
            setOperationRunning(false);
        }
    } else if (t == "act" && !json.contains("hrm") && !json.contains("stp")) {
        // sleeplog sends {"t":"act","act":"activity","ts":...} without hrm and stp; it is not a health record
        qDebug() << "Sleep state:" << json.value("act").toString();
    } else if (t == "hrv") {
        // {"t":"hrv","ts":1763868000000,"hrv":42} one RMSSD reading in ms from the hrvtracking app
        Database::HrvRecord record;
        record.timestamp = QDateTime::fromMSecsSinceEpoch(json.value("ts").toVariant().toLongLong());
        record.value = json.value("hrv").toInt();
        if (record.value > 0) {
            Database::storeHrvRecords({ record });
        }
    } else if (t == "act") {

        qint64 ts = json.value("ts").toVariant().toLongLong(); // timestamp in ms

#if QT_VERSION >= QT_VERSION_CHECK(5, 8, 0)
        QDateTime actDate= QDateTime::fromMSecsSinceEpoch(ts);
#else
        QDateTime actDate = QDateTime::fromTime_t(ts / 1000);
#endif

        m_heartrate = json.value("hrm").toDouble(); // heart rate,
        int steps = json.value("stp").toInt();      // steps
        int mov = json.value("mov").toInt();        // movement intensity
        int rt = json.value("rt").toInt();          // realtime
        QString act;
        if (json.keys().contains("act")) {
            act = json.value("act").toString();
        }
        ActivityKind::Type kind = convertToActivityKind(act);

        if (!rt && (ts > 0)) {
            ActivitySample sample = ActivitySample(actDate, ActivityKind::toHuamiRawType(kind), 100*mov/2048, steps, m_heartrate);
            m_samples << sample;
        } else {
            // On a new day start again from the database, so yesterday's steps are not counted after midnight.
            if (m_stepsDay != QDate::currentDate()) {
                m_steps = Database::stepsOnDay(QDate::currentDate());
                m_stepsDay = QDate::currentDate();
            }
            m_steps += steps;
            qDebug() << "Activity " << actDate << kind << mov << m_steps << m_heartrate  ;
            emit informationChanged(Amazfish::Info::INFO_HEARTRATE, QString::number(m_heartrate));
            emit informationChanged(Amazfish::Info::INFO_STEPS, QString::number(m_steps));
        }
    } else if (t == "actTrksList") {
        QJsonArray trksList = json.value("list").toArray();
        if (trksList.isEmpty()) {
            return;
        }
        QList<QString> trksListQStr;
        for (const QJsonValue &v : std::as_const(trksList)) {
            trksListQStr << v.toString();
        }

        actTrksList(trksListQStr);
    } else if (t == "actTrk") {
        // t:"actTrk", log:"YYYYMMDDx" (e.g. 20240101a), lines:"four lines of the log"/"erase", cnt: "the current packet count"
        m_synced_activity_id = json.value("log").toString();
        int currentPacketCount = json.value("cnt").toInt();
        if (json.keys().contains("lines")) {
            QString lines = json.value("lines").toString();
            if (lines == "erase") {
                m_activityRecords.clear();
            } else {


#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
                const QStringList rows = lines.split('\n', Qt::SkipEmptyParts);
#else
                const QStringList rows = lines.split('\n', QString::SkipEmptyParts);
#endif
                for (const QString &row : rows) {

                    if (row.startsWith("Time,")) {
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
                        BangleActTrkRecord::fromCsvHeader(row.trimmed().split(',', Qt::KeepEmptyParts));
#else
                        BangleActTrkRecord::fromCsvHeader(row.trimmed().split(',', QString::KeepEmptyParts));
#endif
                        continue;                     }

#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
                    BangleActTrkRecord record = BangleActTrkRecord::fromCsvRow(row.trimmed().split(',', Qt::KeepEmptyParts));
#else
                    BangleActTrkRecord record = BangleActTrkRecord::fromCsvRow(row.trimmed().split(',', QString::KeepEmptyParts));
#endif
                    if (record.isValid()) {
                        m_activityRecords.append(record);
                    } else {
                        qWarning() << "Parsing error" << row;
                    }
                }

            }
        } else {
            if (m_activityRecords.count() > 0) {
                saveSportData();
            } else {
                // empty
                AmazfishConfig::instance()->setValue("device/lastsportsyncid", m_synced_activity_id);
            }
            setOperationRunning(false);
        }
    } else if (t == "http") {
        // {"t":"http","url":"https://www.espruino.com/agps/casic.base64","id":"12060707015","timeout":10000}
        if (json.keys().contains("url")) {

            QUrl url(json.value("url").toString());
            QNetworkRequest request(url);

            auto reply = m_manager->get(request);
            reply->setProperty("id", json.value("id").toString());
            qDebug() << "download url" << url;

            connect(reply, &QNetworkReply::finished, this, &BangleJSDevice::networkReply);
        }
    } else {
        qDebug() << "Gadgetbridge type " << t;
    }
}

void BangleJSDevice::networkReply()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) {
        return;
    }
    QString id = reply->property("id").toString();

    UARTService *uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));

    if (!uart) {
        reply->deleteLater();
        return;
    }

    QByteArray data = reply->readAll();
    int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    qDebug() << "HTTP status:" << status << "response size:" << data.size() << reply->errorString()
             << "redirect:" << reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();

    QJsonObject p;
    p.insert("t", "http");
    if (!id.isEmpty()) { // watch matches reply by id, do not invent one
        p.insert("id", id);
    }

    if (reply->error() != QNetworkReply::NoError) {
        p.insert("err", reply->errorString());
    } else if (data.isEmpty()) {
        p.insert("err", QString("Empty response, HTTP status %1").arg(status));
    } else {
        p.insert("resp", QString::fromUtf8(data));
    }

    uart->txJson(p);

    reply->deleteLater();
}

ActivityKind::Type BangleJSDevice::convertToActivityKind(const QString &bangle_kind) {
    static const QHash<QString, ActivityKind::Type> map =
    {
        {"UNKNOWN", ActivityKind::Unknown},
        {"NOT_WORN", ActivityKind::NotWorn},
        {"WALKING", ActivityKind::Walking},
        {"EXERCISE", ActivityKind::Exercise},
        {"LIGHT_SLEEP", ActivityKind::LightSleep},
        {"DEEP_SLEEP", ActivityKind::DeepSleep},
    };
    return map.value(bangle_kind, ActivityKind::Unknown);
}

bool BangleJSDevice::saveActivitySamples() {
    if (!Database::storeActivitySamples(m_samples)) {
        return false;
    }
    m_samples.clear();
    return true;
}

bool BangleJSDevice::saveSportData() {

    m_summary = ActivitySummary();

    auto config = AmazfishConfig::instance();
    uint id = qHash(config->profileName());
    uint devid = qHash(config->pairedAddress());

    m_summary.setProfileId(id);
    m_summary.setDeviceId(devid);

    m_summary.setStartTime(m_activityRecords.first().time());
    m_summary.setEndTime(m_activityRecords.last().time());
    // summary.setActivityKind()
    // summary.setName((ActivityKind::toString(summary.activityKind())) + "-" + summary.startTime().toLocalTime().toString("yyyyMMdd-HHmm"));
    m_summary.setName(m_synced_activity_id);


    bool positionValid = false;
    double maxAlt = -10000;
    double minAlt =  10000;
    double minLatitude  =  360;
    double minLongitude =  360;
    double maxLatitude  = -360;
    double maxLongitude = -360;
    double minHR =  10000.0;
    double maxHR = -10000.0;
    double sumAlt = 0.0;
    double sumLat = 0.0;
    double sumLon = 0.0;
    double sumHR  = 0.0;
    double sumSteps = 0.0;
    int count = 0;
    int countHR = 0;
    int countSteps = 0;

    foreach (const BangleActTrkRecord &record, m_activityRecords) {
        if (record.heartRate() != 0) {
            sumHR += record.heartRate();
            minHR = std::min(minHR, (double)record.heartRate());
            maxHR = std::max(maxHR, (double)record.heartRate());
            countHR++;
        }
        if (record.steps() != 0) {
            sumSteps += record.steps();
            countSteps++;
        }

        if ((record.latitude() == 0.0) && (record.longitude() == 0.0)) {
            continue;
        }
        positionValid = true;
        maxAlt = std::max(maxAlt, record.altitude());
        minAlt = std::min(minAlt, record.altitude());
        maxLatitude  = std::max(maxLatitude,  record.latitude());
        minLatitude  = std::min(minLatitude,  record.latitude());
        maxLongitude = std::max(maxLongitude, record.longitude());
        minLongitude = std::min(minLongitude, record.longitude());

        sumAlt += record.altitude();
        sumLat += record.latitude();
        sumLon += record.longitude();
        count++;

    }

    if (positionValid) {
        m_summary.addMetaData("maxLatitude", QString::number(maxLatitude), "deg");
        m_summary.addMetaData("maxLongitude", QString::number(maxLongitude), "deg");
        m_summary.addMetaData("minLatitude", QString::number(minLatitude), "deg");
        m_summary.addMetaData("minLongitude", QString::number(minLongitude), "deg");
        m_summary.setBaseLatitude(sumLat/count);
        m_summary.setBaseLongitude(sumLon/count);
        m_summary.setBaseAltitude(sumAlt/count);
        m_summary.addMetaData("maxAltitude", QString::number(maxAlt), "meters");
        m_summary.addMetaData("minAltitude", QString::number(minAlt), "meters");
        m_summary.addMetaData("avgAltitude", QString::number(sumAlt/count), "meters");
    }


    // m_summary.addMetaData("totalDuration", QString::number(m_summary.time.totalDuration), "seconds");
    if (countSteps > 0) {
        m_summary.addMetaData("steps", QString::number(sumSteps), "steps");
    }

    if (countHR > 0) {
        m_summary.addMetaData("averageHR", QString::number(sumHR/countHR), "bpm");
        m_summary.addMetaData("maxHR", QString::number(maxHR), "bpm");
        m_summary.addMetaData("minHeartRate", QString::number(minHR), "bpm");
    }

    if (!m_activityRecords.isEmpty()) {
        QDir cachelocation = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QFile gpxFile, tcxFile;

        QDir laufhelden(QDir::homePath() + "/Laufhelden/");

        if (laufhelden.exists()) {
            gpxFile.setFileName(laufhelden.absolutePath() + "/" + m_summary.name() + ".gpx");
            tcxFile.setFileName(laufhelden.absolutePath() + "/" + m_summary.name() + ".tcx");
        } else {
            gpxFile.setFileName(cachelocation.absolutePath() + "/" + m_summary.name() + ".gpx");
            tcxFile.setFileName(cachelocation.absolutePath() + "/" + m_summary.name() + ".tcx");
        }

        // A GPX trkpt needs lat and lon, so write the GPX only with GPS.
        if (count > 0 && gpxFile.open(QIODevice::WriteOnly)) {
            qDebug() << "Saving to" << gpxFile.fileName();
            QTextStream stream( &gpxFile );
            stream << activityRecordsToGpx();
        }
        gpxFile.close();

        if(tcxFile.open(QIODevice::WriteOnly)) {
            qDebug() << "Saving to" << tcxFile.fileName();
            QTextStream stream( &tcxFile );
            stream << activityRecordsToTcx();
        }
        gpxFile.close();

        m_summary.setGPX(tcxFile.fileName());
    }
    m_summary.setValid(!m_activityRecords.isEmpty());

    int saved = Database::storeActivitySummary(m_summary);
    if (saved) {
        AmazfishConfig::instance()->setValue("device/lastsportsyncid", m_synced_activity_id);
    }
    return saved;
}


QString BangleJSDevice::activityRecordsToGpx()
{
    QString str;
    QTextStream out(&str);
    out.setRealNumberPrecision(10);

    out << "<?xml version=\"1.0\" standalone=\"yes\"?>" << endl;
    out << "<?xml-stylesheet type=\"text/xsl\" href=\"details.xsl\"?>" << endl;
    out << "<gpx" << endl;
    out << "version=\"1.1\"" << endl;
    out << "creator=\"Amazfish for SailfishOS\"" << endl;
    out << "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"" << endl;
    out << "xmlns=\"http://www.topografix.com/GPX/1/1\"" << endl;
    out << "xmlns:topografix=\"http://www.topografix.com/GPX/Private/TopoGrafix/0/1\"" << endl;
    out << "xsi:schemaLocation=\"http://www.topografix.com/GPX/1/1 http://www.topografix.com/GPX/1/1/gpx.xsd http://www.garmin.com/xmlschemas/GpxExtensions/v3 http://www.garmin.com/xmlschemas/GpxExtensionsv3.xsd http://www.garmin.com/xmlschemas/TrackPointExtension/v1 http://www.garmin.com/xmlschemas/TrackPointExtensionv1.xsd\"" << endl;
    out << "xmlns:gpxtpx=\"http://www.garmin.com/xmlschemas/TrackPointExtension/v1\">" << endl;

    //Laufhelden compatible metadata
    out << "<metadata>" << endl;
    out << "<name>" << ActivityKind::toString(m_summary.activityKind()) << "</name>" << endl;
    out << "<desc></desc>" << endl;
    out << "<extensions>" << endl;
    out << "<meerun activity=\"" << ActivityKind::toString(m_summary.activityKind()).toLower() << "\" />" << endl;
    out << "</extensions>" << endl;
    out << "</metadata>" << endl;

    out << "<trk>" << endl;
    out << "<trkseg>" << endl;

    foreach (const BangleActTrkRecord &record, m_activityRecords) {
        if ((record.latitude() == 0.0) && (record.longitude() == 0.0)) {
            continue;
        }
        out << "<trkpt lat=\""<< record.latitude() << "\" lon=\"" << record.longitude() << "\">" << endl;
        out << "<ele>" << record.altitude() << "</ele>" << endl;
        out << "<time>" << record.time().toTimeSpec(Qt::OffsetFromUTC).toString(Qt::ISODate) << "</time>" << endl;
        if (record.satellites() != 0) {
            out << "<sat>" << record.satellites() << "</sat>" << endl;
        }
        if (record.hdop() != 0.0) {
            out << "<hdop>" << record.hdop() << "</hdop>" << endl;
        }
        if (record.heartRate() != 0) {
            out << "<extensions><gpxtpx:TrackPointExtension><gpxtpx:hr>" << record.heartRate() << "</gpxtpx:hr></gpxtpx:TrackPointExtension></extensions>" << endl;
        }
        out << "</trkpt>" << endl;
    }

    out << "</trkseg>" << endl;
    out << "</trk>" << endl;
    out << "</gpx>" << endl;

    return str;
}

QString BangleJSDevice::activityRecordsToTcx()
{
    QString str;
    QTextStream out(&str);
    out.setRealNumberPrecision(10);

    out << "<?xml version=\"1.0\" standalone=\"yes\"?>" << endl;
    out << "<TrainingCenterDatabase" << endl;
    out << "xmlns=\"http://www.garmin.com/xmlschemas/TrainingCenterDatabase/v2\"" << endl;
    out << "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"" << endl;
    out << "xsi:schemaLocation=\"http://www.garmin.com/xmlschemas/ActivityExtension/v2" << endl;
    out << "http://www.garmin.com/xmlschemas/ActivityExtensionv2.xsd" << endl;
    out << "http://www.garmin.com/xmlschemas/TrainingCenterDatabase/v2" << endl;
    out << "http://www.garmin.com/xmlschemas/TrainingCenterDatabasev2.xsd\">" << endl;

    out << "<Activities>" << endl;
    out << "<Activity Sport=\"" + ActivityKind::toString(m_summary.activityKind()) + "\">" << endl;
    out << "<Id>" << m_summary.name() << "</Id>" << endl;
    out << "<Lap StartTime=\"" << m_summary.startTime().toTimeSpec(Qt::OffsetFromUTC).toString(Qt::ISODate) << "\">" << endl;

    //TotalTimeSeconds
    ActivitySummary::meta m = m_summary.metaData("activeSeconds");
    if (m.key == "activeSeconds") {
        out << "<TotalTimeSeconds>" << m.value << "</TotalTimeSeconds>" << endl;
    }

    //DistanceMeters
    m = m_summary.metaData("distanceMeters");
    if (m.key == "distanceMeters") {
        out << "<DistanceMeters>" << m.value << "</DistanceMeters>" << endl;
    }

    //Calories
    m = m_summary.metaData("caloriesBurnt");
    if (m.key == "caloriesBurnt") {
        out << "<Calories>" << m.value << "</Calories>" << endl;
    }

    //AverageHeartRateBpm
    m = m_summary.metaData("averageHR");
    if (m.key == "averageHR") {
        out << "<AverageHeartRateBpm><Value>" << m.value << "</Value></AverageHeartRateBpm>" << endl;
    }

    //MaximumHeartRateBpm
    m = m_summary.metaData("maxHR");
    if (m.key == "maxHR") {
        out << "<MaximumHeartRateBpm><Value>" << m.value << "</Value></MaximumHeartRateBpm>" << endl;
    }

    out << "<Track>" << endl;

    foreach (const BangleActTrkRecord &record, m_activityRecords) {
        out << "<Trackpoint>" << endl;
        QDateTime dt = record.time();
        //dt.setTimeZone(QTimeZone::systemTimeZone());
        //dt.setTimeSpec(Qt::OffsetFromUTC);
        out << "<Time>" << dt.toTimeSpec(Qt::OffsetFromUTC).toString(Qt::ISODate) << "</Time>" << endl;

        if ((record.latitude() != 0) && (record.longitude() != 0)) {
            out << "  <Position>" << endl;
            out << "    <LatitudeDegrees>" << record.latitude() << "</LatitudeDegrees>" << endl;
            out << "    <LongitudeDegrees>" << record.longitude() << "</LongitudeDegrees>" << endl;
            out << "  </Position>" << endl;
            out << "  <AltitudeMeters>" << record.altitude() << "</AltitudeMeters>" << endl;
        } else if (!m_summary.hasBaseLocation() && record.barometerAltitude() != 0) {
            // barometer only without any GPS; mixed with GPS altitude it makes false ascents
            out << "  <AltitudeMeters>" << record.barometerAltitude() << "</AltitudeMeters>" << endl;
        }
        if (record.heartRate() != 0) {
            out << "<HeartRateBpm xsi:type=\"HeartRateInBeatsPerMinute_t\"><Value>" << record.heartRate() << "</Value></HeartRateBpm>" << endl;
        }
        out << "</Trackpoint>" << endl;
    }

    out << "</Track>" << endl;

    //Steps
    m = m_summary.metaData("steps");
    if (m.key == "steps") {
        out << "<Extensions>" << endl;
        out << "  <LX xmlns=\"http://www.garmin.com/xmlschemas/ActivityExtension/v2\">" << endl;
        out << "    <Steps>" << m.value << "</Steps>" << endl;
        out << "  </LX>" << endl;
        out << "</Extensions>" << endl;
    }

    out << "</Lap>" << endl;

    //Creator
    out << "<Creator xsi:type=\"Device_t\"><Name>" << AmazfishConfig::instance()->pairedName() << "</Name><UnitId>0000000000</UnitId><ProductId>0000</ProductId><Version><VersionMajor>1</VersionMajor><VersionMinor>0</VersionMinor><BuildMajor>1</BuildMajor><BuildMinor>0</BuildMinor></Version></Creator>" << endl;

    out << "</Activity>" << endl;
    out << "</Activities>" << endl;

    //Author
    out << "<Author xsi:type=\"Application_t\"><Name>Amazfish</Name><Build><Version><VersionMajor>1</VersionMajor><VersionMinor>0</VersionMinor><BuildMajor>1</BuildMajor><BuildMinor>0</BuildMinor></Version></Build><LangID>en</LangID><PartNumber>000-00000-00</PartNumber></Author>" << endl;

    out << "</TrainingCenterDatabase>" << endl;

    return str;

}

void BangleJSDevice::applyDeviceSetting(Amazfish::Settings s) {

    switch(s) {
    case Amazfish::Settings::SETTING_ALARMS:
        setAlarms();
        break;
    case Amazfish::Settings::SETTING_DEVICE_TIME:
        setTime();
        break;
    case Amazfish::Settings::SETTING_USER_PROFILE:
        setUserProfile();
        break;
    case Amazfish::Settings::SETTING_USER_GOAL:
        setUserGoal(AmazfishConfig::instance()->profileFitnessGoal());
        break;
    case Amazfish::Settings::SETTING_USER_ALERT_GOAL:
        setUserGoalAlert(AmazfishConfig::instance()->profileAlertFitnessGoal());
        break;
    }

}

void BangleJSDevice::setUserGoal(uint steps) {
    qDebug() << Q_FUNC_INFO << steps;
    UARTService *uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (!uart){
        return;
    }

    QString cmd = QString(
                      "var h = require(\"Storage\").readJSON(\"health.json\", true) || {};"
                      " h.stepGoal = %1;"
                      " require(\"Storage\").writeJSON(\"health.json\", h);\n"
                      ).arg(steps);
    uart->tx(QByteArray(1, 0x10) + cmd.toUtf8());

}

// Writes the fields Amazfish has into myprofile.json of the "My Profile" app (used by "Calorie Tracker"), keeps the rest
void BangleJSDevice::setUserProfile()
{
    UARTService* uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (!uart) {
        return;
    }

    auto config = AmazfishConfig::instance();
    QString cmd = "var p = require(\"Storage\").readJSON(\"myprofile.json\", true) || {};";
    if (config->profileDOB().isValid()) {
        cmd += QString(" p.birthday = \"%1\";").arg(config->profileDOB().toString("yyyy-MM-dd"));
    }
    // My Profile: 0 male, 1 female, 2 not set; height in meters
    cmd += QString(" p.gender = %1; p.height = %2; p.weight = %3;")
               .arg(config->profileGender() == AmazfishConfig::ProfileGenderMale ? 0 : 1)
               .arg(config->profileHeight() / 100.0)
               .arg(config->profileWeight());
    cmd += " require(\"Storage\").writeJSON(\"myprofile.json\", p);\n";
    qDebug() << Q_FUNC_INFO << cmd;
    uart->tx(QByteArray(1, 0x10) + cmd.toUtf8());
}

void BangleJSDevice::setUserGoalAlert(bool enabled) {
    qDebug() << Q_FUNC_INFO << enabled;
    UARTService *uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (!uart){
        return;
    }

    QString cmd = QString(
                      "var h = require(\"Storage\").readJSON(\"health.json\", true) || {};"
                      " h.stepGoalNotification = %1;"
                      " require(\"Storage\").writeJSON(\"health.json\", h);\n"
                      ).arg(enabled ? "true" : "false");

    uart->tx(QByteArray(1, 0x10) + cmd.toUtf8());

}


void BangleJSDevice::setAlarms()
{

    // t:"alarm", d:[{h:int,m:int,rep:int,on:int},...] - set alarms
    // rep=binary mask of weekdays
    // on is optional, indicates whether the alarm is enabled (default) or disabled

    UARTService *uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (!uart) {
        return;
    }

    auto config = AmazfishConfig::instance();
    QJsonArray alarmsArray;

    for (int n = 1; n <= 5; ++n) {

        QJsonObject alarmObj;
        alarmObj.insert("h", config->alarmHour(n));
        alarmObj.insert("m", config->alarmMinute(n));
        alarmObj.insert("rep", config->alarmRepeatMask(n));  // 0 = one-shot
        alarmObj.insert("on", config->alarmEnabled(n) ? 1 : 0);

        alarmsArray.append(alarmObj);
    }

    QJsonObject root;
    root.insert("t", "alarm");   // singular
    root.insert("d", alarmsArray);

    uart->txJson(root);
}

// ask for list of events stored on device
void BangleJSDevice::forceCalendarSync()
{
    qDebug() << Q_FUNC_INFO;
    UARTService *uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (!uart) {
	return;
    }

    QJsonObject o;
    o.insert("t", "force_calendar_sync_start");
    uart->txJson(o);
}

void BangleJSDevice::syncCalendar(QList<watchfish::CalendarEvent> &eventlist)
{
    qDebug() << Q_FUNC_INFO << eventlist.count();
    if (m_operationRunning) {
        qDebug() << "Operation is running";
        return;
    }
    setOperationRunning(true);

    // The watch rewrites its whole calendar file for every event, so send only the next few
    const int maxEvents = 10;
    QList<watchfish::CalendarEvent> events = eventlist;
    std::sort(events.begin(), events.end(), [](const watchfish::CalendarEvent& a, const watchfish::CalendarEvent& b) {
        return a.start() < b.start();
    });
    m_eventlist = events.mid(0, maxEvents);
    forceCalendarSync();
}

void BangleJSDevice::syncCalendarWithDeviceIds(QList<int> &deviceIds) {
    if (!m_eventlist.has_value()) {
        // BangleApps android sends its own force_calendar_sync_start 2 s after connect, so a second list arrives
        qDebug() << Q_FUNC_INFO << "No calendar sync running, reply ignored";
        return;
    }

    qDebug() << Q_FUNC_INFO << deviceIds << m_event_id_map << m_eventlist->count();

    if (m_eventlist->isEmpty()) {
        // No calendar events — wipe everything from device
        for (int deviceId : deviceIds) {
            removeEventReminder(deviceId);
        }
        m_event_id_map.clear();
        m_eventlist.reset();
        setOperationRunning(false);
        return;
    }

    // Step 1: Device has IDs we have no record of (e.g. after app restart) — remove them
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QSet<int> knownIds = m_event_id_map.values().toSet();
#else
    QSet<int> knownIds(m_event_id_map.values().begin(), m_event_id_map.values().end());
#endif
    for (int deviceId : deviceIds) {
        if (!knownIds.contains(deviceId)) {
            removeEventReminder(deviceId);
        }
    }


    // Step 2: UIDs no longer in eventlist — remove from device and map
    QSet<QString> incomingUids;
    for (const auto &event : *m_eventlist) {
        incomingUids.insert(event.uid());
    }

    QList<QString> toRemove;
    for (auto it = m_event_id_map.constBegin(); it != m_event_id_map.constEnd(); ++it) {
        if (!incomingUids.contains(it.key())) {
            removeEventReminder(it.value());
            toRemove.append(it.key());
        }
    }
    for (const QString &uid : toRemove) {
        m_event_id_map.remove(uid);
    }

    // Step 3: Send events missing from device
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QSet<int> deviceIdSet = deviceIds.toSet();
#else
    QSet<int> deviceIdSet(deviceIds.begin(), deviceIds.end());
#endif
    for (const auto &event : *m_eventlist) {
        const QString uid = event.uid();

        if (!m_event_id_map.contains(uid)) {
            m_event_id_map.insert(uid, m_next_event_id++);
        }

        int id = m_event_id_map[uid];
        if (!deviceIdSet.contains(id)) { // insert
            sendCalendarEvent(id, event);
        } // else update
    }

    m_eventlist.reset();
    setOperationRunning(false);
}


void BangleJSDevice::sendCalendarEvent(int id, const watchfish::CalendarEvent &event)
{
    qDebug() << Q_FUNC_INFO << id;
    // t:"calendar", id:int, type:int, timestamp:seconds, durationInSeconds,
    // title:string, description:string,location:string,calName:string.color:int,allDay:bool - Add a calendar event

    UARTService *uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (!uart) {
        return;
    }

    QJsonObject o;
    // {t:"calendar", id:int, type:int, timestamp:seconds, durationInSeconds, title:string, description:string, location:string, calName:string, color:int, allDay:bool
	// type:int, what is it?
	// color:int e.g. 0xff0000

    QString description = event.description();
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0) // Qt 5
    description.replace(QRegExp("[:~-]{3,}"), "");
#else // Qt 6+
    description.replace(QRegularExpression(R"([:~-]{3,})"), "");
#endif
    o.insert("t", "calendar");
    o.insert("id", id);
    o.insert("type", 0);
    o.insert("timestamp", event.start().toMSecsSinceEpoch() / 1000);
    o.insert("durationInSeconds", event.start().secsTo(event.end()));
    o.insert("title", event.title().left(40));
    o.insert("description", description.left(200));
    o.insert("location", event.location().left(40));
    o.insert("calName", "amazfish");
    o.insert("color", (int)0xffff8446); // Android ARGB, opaque
    o.insert("allDay", event.allDay());
    if (event.alertTime().isValid()) {
        o.insert("reminders", QJsonArray { event.alertTime().toMSecsSinceEpoch() / 1000 });
    }
    uart->txJson(o);

}

void BangleJSDevice::removeEventReminder(int id)
{
    qDebug() << Q_FUNC_INFO << id;
    UARTService *uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (!uart) {
        return;
    }
    QJsonObject o;
    o.insert("t", "calendar-");
    o.insert("id", id);
    uart->txJson(o);
}

/**
 * @brief BangleJSDevice::parseActTrkDateTime
 * parse timestamp from "actTrksList" reply
 * @param str for example "20260406a"
 * @return parsed QDatetime using pattern YYYYMMDD for example 2026-04-06
 */

QDateTime BangleJSDevice::parseActTrkDateTime(const QString &str) {
#if QT_VERSION >= QT_VERSION_CHECK(5, 0, 0)
    static const QRegularExpression re(QStringLiteral("^(\\d{4})(\\d{2})(\\d{2})"));
    const QRegularExpressionMatch m = re.match(str);
    if (!m.hasMatch()) {
        return QDateTime();
    }
    return QDateTime(
        QDate(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt()),
        QTime(0, 0), Qt::UTC);
#else
    static QRegExp re(QLatin1String("^(\\d{4})(\\d{2})(\\d{2})"));
    if (re.indexIn(str) < 0) {
        return QDateTime();
    }
    return QDateTime(
        QDate(re.cap(1).toInt(), re.cap(2).toInt(), re.cap(3).toInt()),
        QTime(0, 0), Qt::UTC);
#endif
}

/**
 * @brief BangleJSDevice::actTrksList
 * @param available list of records on smartwatch
 *
 * removes synced records older than 30 days
 * triggers download of first unsynced record
 */

void BangleJSDevice::actTrksList(const QList<QString> &available)
{
    UARTService *uart = qobject_cast<UARTService*>(service(UARTService::UUID_SERVICE_UART));
    if (!uart) {
        return;
    }

    const QString lastSyncId = AmazfishConfig::instance()->value("device/lastsportsyncid").toString();
    const QDateTime cutoff = QDateTime::currentDateTime().addDays(-30);

    QStringList filesToDelete;
    QString firstToDownload;

    for (const QString &id : available) {
        if (!lastSyncId.isEmpty() && id <= lastSyncId) {
            const QDateTime parsedDate = parseActTrkDateTime(id);
            if (parsedDate.isValid() && parsedDate < cutoff) {
                filesToDelete << QStringLiteral("recorder.log") + id + QStringLiteral(".csv\\1");
            }
            continue;
        }
        qDebug() << "not synced" << id;

        if (firstToDownload.isEmpty()) {
            firstToDownload = id;
        }
    }

    qDebug() << "filesToDelete" << filesToDelete;
    if (!filesToDelete.isEmpty()) {
        QStringList quoted;
        for (const QString &f : std::as_const(filesToDelete)) {
            quoted << QStringLiteral("\"") + f + QStringLiteral("\"");
        }

        const QString cmd = QStringLiteral("[") + quoted.join(QStringLiteral(","))
                            + QStringLiteral("].forEach(f=>require(\"Storage\").erase(f));");

        qDebug().noquote() << cmd;
        uart->tx(QByteArray(1, 0x10) + cmd.toUtf8() + "\n");
    }

    if (firstToDownload.isEmpty()) {
        setOperationRunning(false);
    } else {
        qDebug() << "firstToDownload" << firstToDownload;
        fetchActivityRec(firstToDownload);
    }

}
