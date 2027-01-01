#ifndef BANGLEAPPINFO_H
#define BANGLEAPPINFO_H

#include "abstractfirmwareinfo.h"

#include <QJsonObject>
#include <QStringList>

// A Bangle.js app chosen in the app store page: its entry of apps.json, the address of the app store and the files of
// the installed version to remove first. The page passes it as JSON:
// {"base": "https://banglejs.com/apps/", "app": {"id": ..., "storage": [...]}, "remove": ["old.app.js", ...]}
// An uninstall gives the <id>.info content of the watch: {"uninstall": true, "app": {"id": ..., "files": ..., "data": ...}}
class BangleAppInfo : public AbstractFirmwareInfo {
public:
    BangleAppInfo(const QByteArray& bytes, const QString& path);
    bool supportedOnDevice(const QString& device) const override;

    QJsonObject app() const;
    QString baseUrl() const;
    QStringList filesToRemove() const;
    bool uninstall() const;

private:
    QJsonObject m_app;
    QString m_baseUrl;
    QStringList m_remove;
    bool m_uninstall = false;
};

#endif // BANGLEAPPINFO_H
