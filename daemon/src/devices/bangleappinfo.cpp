#include "bangleappinfo.h"

#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>

BangleAppInfo::BangleAppInfo(const QByteArray& bytes, const QString& path)
{
    m_bytes = bytes;
    m_fileName = path;
    m_type = Invalid;

    QJsonObject json = QJsonDocument::fromJson(bytes).object();
    m_app = json.value("app").toObject();
    m_baseUrl = json.value("base").toString();
    const QJsonArray remove = json.value("remove").toArray();
    for (const QJsonValue& name : remove) {
        m_remove.append(name.toString());
    }

    m_uninstall = json.value("uninstall").toBool();
    if (m_uninstall && !m_app.value("id").toString().isEmpty()) {
        m_type = BangleApp;
        m_version = QObject::tr("Uninstall %1").arg(m_app.value("name").toString());
    } else if (!m_app.value("id").toString().isEmpty() && m_app.value("storage").isArray() && !m_baseUrl.isEmpty()) {
        m_type = BangleApp;
        m_version = QObject::tr("%1 %2").arg(m_app.value("name").toString(), m_app.value("version").toString());
    }
    qDebug() << Q_FUNC_INFO << m_type << m_app.value("id").toString() << m_remove;
}

bool BangleAppInfo::supportedOnDevice(const QString& device) const
{
    Q_UNUSED(device);
    return m_type == BangleApp;
}

QJsonObject BangleAppInfo::app() const
{
    return m_app;
}

QString BangleAppInfo::baseUrl() const
{
    return m_baseUrl;
}

QStringList BangleAppInfo::filesToRemove() const
{
    return m_remove;
}

bool BangleAppInfo::uninstall() const
{
    return m_uninstall;
}
