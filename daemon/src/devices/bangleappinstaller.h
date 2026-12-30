#ifndef BANGLEAPPINSTALLER_H
#define BANGLEAPPINSTALLER_H

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QObject>
#include <QStringList>
#include <QTimer>

class QNetworkAccessManager;
class QNetworkReply;

// Installs or updates a Bangle.js app as the App Loader of banglejs.com does: downloads the files of the app, removes
// the files of the installed version and writes the new ones with require('Storage').write in chunks, then the
// <id>.info file. Each command line asks the watch for an acknowledgement, the next line goes after it.
// The caller restarts the watch (load()) afterwards, so that new widgets and boot code run.
class BangleAppInstaller : public QObject {
    Q_OBJECT
public:
    explicit BangleAppInstaller(QNetworkAccessManager* manager, QObject* parent = nullptr);

    // A file of the app as written to the watch
    struct File {
        QString name;
        QByteArray content;
        bool evaluate = false; // content is JavaScript that gives the data
        bool dataFile = false; // written only when the watch does not have it yet, kept on update
    };

    bool start(const QJsonObject& app, const QString& baseUrl, const QStringList& remove);
    // info: the <id>.info content of the watch (id, name, files, data)
    bool startUninstall(const QJsonObject& info);
    // contents: .firmware of BangleFirmwareInfo; the watch restarts at the end
    bool startFirmware(const QByteArray& contents);
    // the watch refused a line: {t:"appError", msg}
    void watchError(const QString& message);
    void acknowledged(int line);
    bool running() const;

    // The command lines, without the acknowledgement; public for the unit test
    static QList<QByteArray> commands(const QJsonObject& app, const QList<File>& files, const QStringList& remove);
    static QByteArray appInfo(const QJsonObject& app, const QList<File>& files);
    static QList<QByteArray> uninstallCommands(const QString& files, const QString& data);
    static QList<QByteArray> firmwareCommands(const QByteArray& contents);

    Q_SIGNAL void send(const QByteArray& line);
    Q_SIGNAL void progress(int percent);
    Q_SIGNAL void finished(bool ok, const QString& message);

private:
    void downloadNext();
    void downloaded(QNetworkReply* reply);
    void sendLine();
    void fail(const QString& message);

    QNetworkAccessManager* m_manager;
    QJsonObject m_app;
    QString m_baseUrl;
    QStringList m_remove;
    QList<QJsonObject> m_toDownload; // storage and data entries with a url
    QList<File> m_files;
    QList<QByteArray> m_lines;
    QString m_doneMessage;
    int m_line = -1; // the line waiting for its acknowledgement
    QTimer m_timeout;
};

#endif // BANGLEAPPINSTALLER_H
