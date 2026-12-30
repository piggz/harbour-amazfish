#include "bangleappinstaller.h"

#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

// Bytes of a file in one Storage.write, as Const.UPLOAD_CHUNKSIZE of the App Loader
static const int ChunkSize = 1024;
// The longest wait for the acknowledgement of one line
static const int TimeoutMsecs = 15000;

BangleAppInstaller::BangleAppInstaller(QNetworkAccessManager* manager, QObject* parent)
    : QObject(parent)
    , m_manager(manager)
{
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(TimeoutMsecs);
    connect(&m_timeout, &QTimer::timeout, this, [this]() {
        fail(tr("The watch did not answer"));
    });
}

bool BangleAppInstaller::running() const
{
    return !m_toDownload.isEmpty() || m_line >= 0;
}

bool BangleAppInstaller::start(const QJsonObject& app, const QString& baseUrl, const QStringList& remove)
{
    if (running()) {
        return false;
    }
    m_app = app;
    m_baseUrl = baseUrl.endsWith("/") ? baseUrl : baseUrl + "/";
    m_remove = remove;
    m_doneMessage = tr("%1 installed").arg(app.value("name").toString());
    m_files.clear();
    m_lines.clear();
    m_toDownload.clear();

    QList<QJsonObject> entries;
    for (const QJsonValue& value : app.value("storage").toArray()) {
        entries.append(value.toObject());
    }
    for (const QJsonValue& value : app.value("data").toArray()) {
        QJsonObject entry = value.toObject();
        // a data entry with only a name is a file the app writes itself
        if (entry.contains("url") || entry.contains("content")) {
            entry.insert("dataFile", true);
            entries.append(entry);
        }
    }
    for (const QJsonObject& entry : entries) {
        // a file for other watches only, e.g. {"supports": ["BANGLEJS"]}
        const QVariantList supports = entry.value("supports").toArray().toVariantList();
        if (entry.contains("supports") && !supports.contains(QString("BANGLEJS2"))) {
            continue;
        }
        if (entry.contains("content")) {
            File file;
            file.name = entry.value("name").toString();
            file.content = entry.value("content").toString().toUtf8();
            file.evaluate = entry.value("evaluate").toBool();
            file.dataFile = entry.value("dataFile").toBool();
            m_files.append(file);
        } else {
            m_toDownload.append(entry);
        }
    }
    emit progress(0);
    downloadNext();
    return true;
}

bool BangleAppInstaller::startUninstall(const QJsonObject& info)
{
    if (running()) {
        return false;
    }
    m_app = info;
    m_toDownload.clear();
    m_doneMessage = tr("%1 uninstalled").arg(info.value("name").toString());
    m_lines = uninstallCommands(info.value("files").toString(), info.value("data").toString());
    if (m_lines.isEmpty()) {
        // an .info without files: remove the .info itself, as the App Loader does
        m_lines = uninstallCommands(info.value("id").toString() + ".info", QString());
    }
    emit progress(0);
    m_line = 0;
    sendLine();
    return true;
}

bool BangleAppInstaller::startFirmware(const QByteArray& contents)
{
    if (running()) {
        return false;
    }
    m_app = QJsonObject();
    m_toDownload.clear();
    m_doneMessage = tr("Firmware sent, the watch restarts and installs it");
    m_lines = firmwareCommands(contents);
    emit progress(0);
    m_line = 0;
    sendLine();
    return true;
}

void BangleAppInstaller::watchError(const QString& message)
{
    if (m_line >= 0) {
        fail(message);
    }
}

void BangleAppInstaller::downloadNext()
{
    if (m_toDownload.isEmpty()) {
        m_lines = commands(m_app, m_files, m_remove);
        m_line = 0;
        sendLine();
        return;
    }
    QString url = m_baseUrl + "apps/" + m_app.value("id").toString() + "/" + m_toDownload.first().value("url").toString();
    qDebug() << Q_FUNC_INFO << url;
    QNetworkReply* reply = m_manager->get(QNetworkRequest(QUrl(url)));
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        downloaded(reply);
    });
}

void BangleAppInstaller::downloaded(QNetworkReply* reply)
{
    reply->deleteLater();
    if (reply->error() != QNetworkReply::NoError) {
        fail(tr("Download failed: %1").arg(reply->url().toString()));
        return;
    }
    QJsonObject entry = m_toDownload.takeFirst();
    File file;
    file.name = entry.value("name").toString();
    file.content = reply->readAll();
    file.evaluate = entry.value("evaluate").toBool();
    file.dataFile = entry.value("dataFile").toBool();
    m_files.append(file);
    downloadNext();
}

void BangleAppInstaller::sendLine()
{
    QByteArray ack = "Bluetooth.println(JSON.stringify({t:\"appAck\",n:" + QByteArray::number(m_line) + "}))";
    emit send(m_lines.at(m_line) + ";" + ack + "\n");
    m_timeout.start();
}

void BangleAppInstaller::acknowledged(int line)
{
    if (line != m_line) {
        return;
    }
    m_line++;
    emit progress(m_line * 100 / m_lines.size());
    if (m_line < m_lines.size()) {
        sendLine();
        return;
    }
    m_timeout.stop();
    m_line = -1;
    qDebug() << Q_FUNC_INFO << "done" << m_app.value("id").toString() << m_lines.size() << "lines";
    emit finished(true, m_doneMessage);
}

void BangleAppInstaller::fail(const QString& message)
{
    qWarning() << Q_FUNC_INFO << message;
    m_timeout.stop();
    m_toDownload.clear();
    m_line = -1;
    emit finished(false, message);
}

// A JavaScript string of a file name
static QByteArray quoted(const QString& text)
{
    QByteArray escaped = text.toUtf8();
    escaped.replace("\\", "\\\\");
    escaped.replace("\"", "\\\"");
    return "\"" + escaped + "\"";
}

static QList<QByteArray> writeCommands(const QString& name, const QByteArray& content)
{
    QList<QByteArray> lines;
    QByteArray write = "require('Storage').write(" + quoted(name) + ",";
    if (content.isEmpty()) {
        lines.append("\x10" + write + "\"\")");
        return lines;
    }
    for (int offset = 0; offset < content.size(); offset += ChunkSize) {
        QByteArray data = "atob(\"" + content.mid(offset, ChunkSize).toBase64() + "\")";
        if (offset == 0) {
            // the first write gives the size of the whole file
            lines.append("\x10" + write + data + ",0," + QByteArray::number(content.size()) + ")");
        } else {
            lines.append("\x10" + write + data + "," + QByteArray::number(offset) + ")");
        }
    }
    return lines;
}

QList<QByteArray> BangleAppInstaller::commands(const QJsonObject& app, const QList<File>& files,
    const QStringList& remove)
{
    QList<QByteArray> lines;
    for (const QString& name : remove) {
        lines.append("\x10require('Storage').erase(" + quoted(name) + ")");
    }
    for (const File& file : files) {
        QList<QByteArray> fileLines;
        if (file.evaluate) {
            QByteArray js = file.content.trimmed();
            if (js.endsWith(";")) {
                js.chop(1);
            }
            fileLines.append("\x10require('Storage').write(" + quoted(file.name) + "," + js + ")");
        } else {
            fileLines = writeCommands(file.name, file.content);
        }
        if (file.dataFile) {
            // keep the data the app already has
            lines.append("\x10_e=require('Storage').read(" + quoted(file.name) + ")===undefined");
            for (QByteArray& line : fileLines) {
                line.insert(1, "if(_e)");
            }
        }
        lines.append(fileLines);
    }
    // a RAM app or a default configuration has no info file
    QString type = app.value("type").toString();
    if (type != "RAM" && type != "defaultconfig") {
        lines.append(writeCommands(app.value("id").toString() + ".info", appInfo(app, files)));
    }
    return lines;
}

QByteArray BangleAppInstaller::appInfo(const QJsonObject& app, const QList<File>& files)
{
    QString id = app.value("id").toString();
    QJsonObject json;
    json.insert("id", id);
    json.insert("name", app.contains("shortName") ? app.value("shortName") : app.value("name"));
    if (app.contains("type") && app.value("type").toString() != "app") {
        json.insert("type", app.value("type"));
    }
    QStringList names;
    names.append(id + ".info");
    for (const File& file : files) {
        if (file.name == id + ".app.js") {
            json.insert("src", file.name);
        }
        if (file.name == id + ".img") {
            json.insert("icon", file.name);
        }
        if (!file.dataFile) {
            names.append(file.name);
        }
    }
    const QStringList keys = { "sortorder", "version", "tags" };
    for (const QString& key : keys) {
        if (app.contains(key)) {
            json.insert(key, app.value(key));
        }
    }
    json.insert("files", names.join(","));
    // "data1,data2;storage1,storage2", as AppInfo.makeDataString
    QStringList dataFiles;
    QStringList storageFiles;
    for (const QJsonValue& value : app.value("data").toArray()) {
        QJsonObject entry = value.toObject();
        QString name = entry.contains("name") ? entry.value("name").toString() : entry.value("wildcard").toString();
        if (entry.value("storageFile").toBool()) {
            storageFiles.append(name);
        } else {
            dataFiles.append(name);
        }
    }
    if (!storageFiles.isEmpty()) {
        json.insert("data", dataFiles.join(",") + ";" + storageFiles.join(","));
    } else if (!dataFiles.isEmpty()) {
        json.insert("data", dataFiles.join(","));
    }
    return QJsonDocument(json).toJson(QJsonDocument::Compact);
}

// A JavaScript regular expression for a file name with * and ?, as globToRegex of the App Loader
static QByteArray globRegex(const QString& glob, bool storageFile)
{
    const QString escape = ".*+-?^${}()|[]\\/";
    QByteArray regex = "/^";
    for (const QChar c : glob) {
        if (c == '?') {
            regex += ".";
        } else if (c == '*') {
            regex += ".*";
        } else if (escape.contains(c)) {
            regex += "\\" + QString(c).toUtf8();
        } else {
            regex += QString(c).toUtf8();
        }
    }
    // a storage file has its chunk number in the last character of the name
    if (storageFile) {
        regex += "\\x01";
    }
    return regex + "$/";
}

// As Comms.removeApp of the App Loader: the files of the app, then its data files (data: "data1,data2;storage1,storage2")
QList<QByteArray> BangleAppInstaller::uninstallCommands(const QString& files, const QString& data)
{
    QList<QByteArray> lines;
    // no Qt::SkipEmptyParts: Sailfish OS has Qt 5.6
    const QStringList names = files.split(",");
    for (const QString& name : names) {
        if (name.isEmpty()) {
            continue;
        }
        lines.append("\x10require('Storage').erase(" + quoted(name) + ")");
    }
    const QStringList parts = data.split(";");
    const QStringList dataFiles = parts.value(0).split(",");
    const QStringList storageFiles = parts.value(1).split(",");
    for (const QString& name : dataFiles) {
        if (name.isEmpty()) {
            continue;
        }
        if (name.contains('*') || name.contains('?')) {
            lines.append("\x10require('Storage').list(" + globRegex(name, false)
                + ").forEach(f=>require('Storage').erase(f))");
        } else {
            lines.append("\x10require('Storage').erase(" + quoted(name) + ")");
        }
    }
    for (const QString& name : storageFiles) {
        if (name.isEmpty()) {
            continue;
        }
        if (name.contains('*') || name.contains('?')) {
            lines.append("\x10require('Storage').list(" + globRegex(name, true)
                + ").forEach(f=>require('Storage').open(f.substring(0,f.length-1),'r').erase())");
        } else {
            lines.append("\x10require('Storage').open(" + quoted(name) + ",'r').erase()");
        }
    }
    return lines;
}

// As the Firmware Update app of the App Loader: refuse the old DFU 2v10.219 and 2v10.236 (they cannot read .firmware),
// write .firmware, restart. The check line answers {t:"appError"} before its acknowledgement when the watch cannot
// take the file.
QList<QByteArray> BangleAppInstaller::firmwareCommands(const QByteArray& contents)
{
    QList<QByteArray> lines;
    lines.append("\x10(function(){var c=E.CRC32(E.memoryArea(0xF7000,0x7000)),m;"
                 "if(c==1339551013||c==1207580954)m=\"The bootloader (DFU) of the watch is too old, update it first\";"
                 "else if(require('Storage').getFree()<"
        + QByteArray::number(contents.size())
        + ")m=\"Not enough free storage on the watch\";"
          "if(m)Bluetooth.println(JSON.stringify({t:\"appError\",msg:m}));})()");
    lines.append(writeCommands(".firmware", contents));
    lines.append("\x10setTimeout(()=>E.showMessage(\"Rebooting...\"),50);setTimeout(()=>E.reboot(),1000)");
    return lines;
}
