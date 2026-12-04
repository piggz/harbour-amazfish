#ifndef ASTEROID_OS_DEVICE__H
#define ASTEROID_OS_DEVICE__H

#include "abstractdevice.h"

class AsteroidOSDevice : public AbstractDevice
{
    Q_OBJECT

public:
    explicit AsteroidOSDevice(const QString &pairedName, QObject *parent = nullptr);

    Amazfish::Features supportedFeatures() const override;
    Amazfish::DataTypes supportedDataTypes() const override;
    QString deviceType() const override;
    void sendAlert(const Amazfish::WatchNotification &notification) override;
    void incomingCall(const QString &caller) override;
    void incomingCallEnded() override;
    AbstractFirmwareInfo *firmwareInfo(const QByteArray &bytes, const QString &path) override;
    void setMusicStatus(bool playing, const QString &title, const QString &artist, const QString &album, int duration = 0, int position = 0) override;
    void requestScreenshot() override;

protected:
    void onPropertiesChanged(const QString &interface, QVariantMap map, const QStringList &list);
    QBLEService* drv_createService(const QString &uuid, const QString &path) override;

private:
    void initialise();

    Q_SLOT void authenticated(bool ready);

    void refreshInformation() override;
    QString information(Amazfish::Info i) const override;

    void sendWeather(CurrentWeather* weather) override;

    Q_SLOT void serviceEvent(const QString &characteristic, uint8_t event, uint8_t data);

    Q_SLOT void screenshotReceived(QByteArray data);

    int m_prevVolume = 50;

};

#endif // ASTEROID_OS_DEVICE__H
