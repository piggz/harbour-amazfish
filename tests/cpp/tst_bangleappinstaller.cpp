#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QtTest>

#include "devices/bangleappinfo.h"
#include "devices/bangleappinstaller.h"
#include "devices/banglefirmwareinfo.h"

class TestBangleAppInstaller : public QObject {
    Q_OBJECT

private slots:
    void appInfoFromPackage();
    void chunkedWrite();
    void evaluateRemoveAndData();
    void infoFile();
    void uninstall();
    void firmware();
    void firmware_data();
};

static QJsonObject json(const QByteArray& text)
{
    return QJsonDocument::fromJson(text).object();
}

void TestBangleAppInstaller::appInfoFromPackage()
{
    BangleAppInfo info("{\"base\":\"https://banglejs.com/apps/\",\"app\":{\"id\":\"widbat\",\"name\":\"Battery Level\","
                       "\"version\":\"0.13\",\"storage\":[]},\"remove\":[\"widbat.info\",\"widbat.wid.js\"]}",
        "data:");
    QCOMPARE(info.type(), AbstractFirmwareInfo::BangleApp);
    QCOMPARE(info.version(), QString("Battery Level 0.13"));
    QCOMPARE(info.filesToRemove(), QStringList({ "widbat.info", "widbat.wid.js" }));
    QVERIFY(info.supportedOnDevice("Bangle.js 30ef"));

    BangleAppInfo other(QByteArray("\xd0\x00\xd0\x0d", 4), "/home/user/app.prg");
    QCOMPARE(other.type(), AbstractFirmwareInfo::Invalid);
}

// 2500 bytes in 3 writes at 0, 1024 and 2048; the first gives the size; the content comes back from base64
void TestBangleAppInstaller::chunkedWrite()
{
    BangleAppInstaller::File file;
    file.name = "big.app.js";
    for (int i = 0; i < 2500; i++) {
        file.content.append(char('a' + i % 26));
    }
    QList<QByteArray> lines
        = BangleAppInstaller::commands(json("{\"id\":\"big\",\"name\":\"Big\"}"), { file }, QStringList());
    QCOMPARE(lines.size(), 3 + 1); // + big.info

    QRegularExpression write("^\\x10require\\('Storage'\\)\\.write\\(\"big\\.app\\.js\",atob\\(\"([^\"]*)\"\\),([0-9,]+)\\)$");
    QByteArray back;
    QStringList offsets;
    for (int i = 0; i < 3; i++) {
        QRegularExpressionMatch match = write.match(QString::fromUtf8(lines.at(i)));
        QVERIFY2(match.hasMatch(), lines.at(i).left(80));
        back.append(QByteArray::fromBase64(match.captured(1).toUtf8()));
        offsets.append(match.captured(2));
    }
    QCOMPARE(offsets, QStringList({ "0,2500", "1024", "2048" }));
    QCOMPARE(back, file.content);
    QVERIFY(lines.at(3).startsWith("\x10require('Storage').write(\"big.info\",atob(\""));
}

void TestBangleAppInstaller::evaluateRemoveAndData()
{
    BangleAppInstaller::File icon;
    icon.name = "demo.img";
    icon.content = "require(\"heatshrink\").decompress(atob(\"AAAA\"));\n";
    icon.evaluate = true;
    BangleAppInstaller::File settings;
    settings.name = "demo.json";
    settings.content = "{}";
    settings.dataFile = true;

    QList<QByteArray> lines = BangleAppInstaller::commands(json("{\"id\":\"demo\",\"name\":\"Demo\"}"),
        { icon, settings }, { "demo.info", "demo.app.js" });
    QCOMPARE(lines.at(0), QByteArray("\x10require('Storage').erase(\"demo.info\")"));
    QCOMPARE(lines.at(1), QByteArray("\x10require('Storage').erase(\"demo.app.js\")"));
    // evaluated: the expression without the semicolon
    QCOMPARE(lines.at(2),
        QByteArray("\x10require('Storage').write(\"demo.img\",require(\"heatshrink\").decompress(atob(\"AAAA\")))"));
    // data: only when the watch has no such file
    QCOMPARE(lines.at(3), QByteArray("\x10_e=require('Storage').read(\"demo.json\")===undefined"));
    QCOMPARE(lines.at(4), QByteArray("\x10if(_e)require('Storage').write(\"demo.json\",atob(\"e30=\"),0,2)"));
}

// As AppInfo.createAppJSON of the App Loader
void TestBangleAppInstaller::infoFile()
{
    QJsonObject app = json("{\"id\":\"workoutpick\",\"name\":\"Workout Picker\",\"shortName\":\"Workout\","
                           "\"version\":\"0.01\",\"tags\":\"outdoors,fitness\",\"type\":\"app\","
                           "\"data\":[{\"name\":\"workoutpick.json\"},{\"wildcard\":\"wp.*\",\"storageFile\":true}]}");
    BangleAppInstaller::File lib;
    lib.name = "workoutpick";
    BangleAppInstaller::File main;
    main.name = "workoutpick.app.js";
    BangleAppInstaller::File icon;
    icon.name = "workoutpick.img";
    icon.evaluate = true;

    QJsonObject info = json(BangleAppInstaller::appInfo(app, { lib, main, icon }));
    QCOMPARE(info.value("id").toString(), QString("workoutpick"));
    QCOMPARE(info.value("name").toString(), QString("Workout"));
    QVERIFY(!info.contains("type")); // "app" is the default
    QCOMPARE(info.value("src").toString(), QString("workoutpick.app.js"));
    QCOMPARE(info.value("icon").toString(), QString("workoutpick.img"));
    QCOMPARE(info.value("version").toString(), QString("0.01"));
    QCOMPARE(info.value("tags").toString(), QString("outdoors,fitness"));
    QCOMPARE(info.value("files").toString(), QString("workoutpick.info,workoutpick,workoutpick.app.js,workoutpick.img"));
    QCOMPARE(info.value("data").toString(), QString("workoutpick.json;wp.*"));
}

// As Comms.removeApp of the App Loader: files, data files (exact or with wildcards), storage files
void TestBangleAppInstaller::uninstall()
{
    QList<QByteArray> lines
        = BangleAppInstaller::uninstallCommands("rec.info,rec.app.js,", "rec.json,rec.*.csv;rec.log,rec.l?g*");
    QCOMPARE(lines.size(), 6);
    QCOMPARE(lines.at(0), QByteArray("\x10require('Storage').erase(\"rec.info\")"));
    QCOMPARE(lines.at(1), QByteArray("\x10require('Storage').erase(\"rec.app.js\")"));
    QCOMPARE(lines.at(2), QByteArray("\x10require('Storage').erase(\"rec.json\")"));
    QCOMPARE(lines.at(3),
        QByteArray("\x10require('Storage').list(/^rec\\..*\\.csv$/).forEach(f=>require('Storage').erase(f))"));
    QCOMPARE(lines.at(4), QByteArray("\x10require('Storage').open(\"rec.log\",'r').erase()"));
    QCOMPARE(lines.at(5),
        QByteArray("\x10require('Storage').list(/^rec\\.l.g.*\\x01$/)"
                   ".forEach(f=>require('Storage').open(f.substring(0,f.length-1),'r').erase())"));

    // no data
    QCOMPARE(BangleAppInstaller::uninstallCommands("w.info,w.wid.js", QString()).size(), 2);

    BangleAppInfo info("{\"uninstall\":true,\"app\":{\"id\":\"rec\",\"name\":\"Recorder\",\"files\":\"rec.info\"}}",
        "data:");
    QCOMPARE(info.type(), AbstractFirmwareInfo::BangleApp);
    QVERIFY(info.uninstall());
    QCOMPARE(info.version(), QString("Uninstall Recorder"));
}

void TestBangleAppInstaller::firmware_data()
{
    QTest::addColumn<QString>("file");
    QTest::newRow("zip") << "bangle-firmware.zip";
    QTest::newRow("zip in a zip") << "bangle-firmware-twice.zip";
}

// The application of manifest.json (3000 bytes) behind the header of the Firmware Update app, written to .firmware
void TestBangleAppInstaller::firmware()
{
    QFETCH(QString, file);
    QFile zip(QStringLiteral(TEST_DATA_DIR "/") + file);
    QVERIFY(zip.open(QIODevice::ReadOnly));
    BangleFirmwareInfo info(zip.readAll(), "/home/user/espruino_2v99_banglejs2.zip");
    QCOMPARE(info.type(), AbstractFirmwareInfo::Firmware);
    QCOMPARE(info.version(), QString("Firmware espruino_2v99_banglejs2"));

    QByteArray contents = info.storageContents();
    QCOMPARE(contents.size(), 16 + 3000);
    // address 0x26000, size 3000, CRC32 0x225c866f, version 0x12345678, little endian
    QCOMPARE(contents.left(16).toHex(), QByteArray("00600200b80b00006f865c2278563412"));
    for (int i = 0; i < 3000; i++) {
        QCOMPARE(quint8(contents.at(16 + i)), quint8((i * 7 + i / 256) % 256));
    }

    QList<QByteArray> lines = BangleAppInstaller::firmwareCommands(contents);
    QCOMPARE(lines.size(), 1 + 3 + 1); // check, 3016 bytes in 3 chunks, reboot
    QVERIFY(lines.first().contains("getFree()<3016"));
    QVERIFY(lines.at(1).startsWith("\x10require('Storage').write(\".firmware\",atob(\""));
    QVERIFY(lines.at(1).endsWith(",0,3016)"));
    QVERIFY(lines.last().contains("E.reboot()"));

    BangleFirmwareInfo notZip("not a zip", "/home/user/a.zip");
    QCOMPARE(notZip.type(), AbstractFirmwareInfo::Invalid);
}

QTEST_GUILESS_MAIN(TestBangleAppInstaller)
#include "tst_bangleappinstaller.moc"
