#ifdef QT_QML_DEBUG
#include <QtQuick>
#endif

#include <QApplication>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickView>
#include <QQuickWindow>

#ifdef MER_EDITION_SAILFISH
#include <sailfishapp.h>
#else
#include <QQmlApplicationEngine>
#endif

#include <QLoggingCategory>
#include <QStandardPaths>
#include <QTranslator>
#ifdef UUITK_EDITION
#include <QFileInfo>
#endif

#include "screenshotsteps.h"

#include "datasource.h"
#include "sportsdatamodel.h"
#include "paimodel.h"
#include "sportsmetamodel.h"
#include "daemoninterface.h"
#include "amazfish.h"

#include "weather/citysearchmodel.h"
#include "weather/citymanager.h"
#include "weather/city.h"
#include "weather/currentweather.h"

#include "trackloader.h"
#include "amazfishconfig.h"

#include "o2/src/o2.h"

QByteArray encryptDecrypt(QByteArray toEncrypt) {
    char       key    = 'K';
    QByteArray output = toEncrypt;

    for (int i = 0; i < toEncrypt.size(); i++) {
        output[i] = toEncrypt.at(i) ^ key;
    }

    return output;
}

int main(int argc, char *argv[])
{
#ifdef PROJECT_GIT_VERSION
    qDebug() << "Starting harbour-amazfish-ui " << PROJECT_GIT_VERSION;
#endif

    QGuiApplication *app;
#ifdef MER_EDITION_SAILFISH
    app = SailfishApp::application(argc, argv);
#else
    app = new QApplication(argc, argv);

  {
    QString tr_path(TRANSLATION_FOLDER);
    if ( !tr_path.isEmpty() ) {
        QString locale = QLocale::system().name();
        QTranslator *translator = new QTranslator();

        if ( !translator->load(QLocale(), "harbour-amazfish-ui", "-", tr_path) ) {
            qWarning() << "Failed to load translation for " << locale << " " << tr_path;
        }

        app->installTranslator(translator);
      }

  }

#endif

    QCoreApplication::setOrganizationName("harbour-amazfish");
    QCoreApplication::setOrganizationDomain("piggz.co.uk");
    QCoreApplication::setApplicationName("harbour-amazfish");
    QGuiApplication::setApplicationDisplayName("Amazfish");

#ifdef PROJECT_GIT_VERSION
    // Flatpak sets all file times to a constant, so Qt cannot see that QML in qrc changed. One cache per version.
    if (qEnvironmentVariableIsEmpty("QML_DISK_CACHE_PATH")) {
        QString cachePath = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        cachePath += QStringLiteral("/qmlcache-") + PROJECT_GIT_VERSION;
        qputenv("QML_DISK_CACHE_PATH", cachePath.toUtf8());
    }
#endif

    // disable new QML connection syntax debug messages for as long as
    // older Qt versions (5.12 and older) are supported
    QLoggingCategory::setFilterRules(QStringLiteral("qt.qml.connections=false"));

#if (QT_VERSION >= QT_VERSION_CHECK(5, 11, 0))
    // add fallback icon path
    QIcon::setFallbackSearchPaths(QIcon::fallbackSearchPaths() << ":qml/custom-icons");

    qDebug() << QIcon::themeSearchPaths() << QIcon::fallbackSearchPaths();
#endif

    qmlRegisterType<CitySearchModel>("org.SfietKonstantin.weatherfish", 1, 0, "CitySearchModel");
    qmlRegisterType<CityManager>("org.SfietKonstantin.weatherfish", 1, 0, "CityManager");
    qmlRegisterType<City>("org.SfietKonstantin.weatherfish", 1, 0, "City");
    qmlRegisterType<CurrentWeather>("org.SfietKonstantin.weatherfish", 1, 0, "CurrentWeather");
    qmlRegisterType<TrackLoader>("uk.co.piggz.amazfish", 1, 0, "TrackLoader");
    qmlRegisterType<O2>("com.pipacs.o2", 1, 0, "O2");

    qmlRegisterUncreatableType<DataSource>("uk.co.piggz.amazfish", 1, 0, "DataSource", "Data Source type available only for enum datatypes");
    qmlRegisterUncreatableType<Amazfish>("uk.co.piggz.amazfish", 1, 0, "Amazfish", "Amazfish type available only for enum datatypes");

    qmlRegisterSingletonType<AmazfishConfig>("uk.co.piggz.amazfish", 1, 0, "AmazfishConfig", AmazfishConfig::qmlInstance);


#ifdef MER_EDITION_SAILFISH
    QQuickView* view = SailfishApp::createView();
    QQmlEngine* engine = view->engine();
#else
    QQmlApplicationEngine* engine = new QQmlApplicationEngine();
#endif

    SportsDataModel sportsDataModel;
    SportsMetaModel sportsMetaModel;
    PaiModel paiModel;
    DaemonInterface daemonInterface(engine);

    engine->rootContext()->setContextProperty("DaemonInterfaceInstance", &daemonInterface);
    engine->rootContext()->setContextProperty("SportsModel", &sportsDataModel);
    engine->rootContext()->setContextProperty("SportsMeta", &sportsMetaModel);
    engine->rootContext()->setContextProperty("PaiModel", &paiModel);

    engine->rootContext()->setContextProperty("STRAVA_CLIENT_SECRET", encryptDecrypt("}{s{--z*.x{y{ss///x/x){*xz{(|yy/{syr-/})"));
    engine->rootContext()->setContextProperty("STRAVA_CLIENT_ID", "13707");

#ifdef DISABLE_SYSTEMD
    engine->rootContext()->setContextProperty("ENABLE_SYSTEMD", "NO");
#else
    engine->rootContext()->setContextProperty("ENABLE_SYSTEMD", "YES");
#endif

    QQuickWindow* window = nullptr;
    QObject* rootObject = nullptr;
#ifdef MER_EDITION_SAILFISH
    view->setSource(QUrl("qrc:/qml/harbour-amazfish.qml"));
    view->show();
    window = view;
    rootObject = view->rootObject();
#elif UUITK_EDITION
    engine->rootContext()->setContextProperty("APPLICATION_FILE_DIR", QFileInfo(QCoreApplication::applicationFilePath()).absolutePath());
    engine->load(QUrl("qrc:/qml/harbour-amazfish.qml"));
    if (!engine->rootObjects().isEmpty()) {
        rootObject = engine->rootObjects().at(0);
        window = qobject_cast<QQuickWindow*>(rootObject);
    }
#else
    engine->load(QUrl("qrc:/qml/harbour-amazfish.qml"));
    if (engine->rootObjects().isEmpty()) {
        return -1;
    }

    rootObject = engine->rootObjects().at(0);
    window = qobject_cast<QQuickWindow*>(rootObject);
    if (window) {
        window->setIcon(QIcon(":/icons/172x172/harbour-amazfish-ui.png"));
    }

#endif

    // For tests: run the screenshot steps from tests/screenshots.steps, then quit.
    const QString stepsFile = QString::fromLocal8Bit(qgetenv("AMAZFISH_SCREENSHOT_STEPS"));
    if (!stepsFile.isEmpty() && window && rootObject) {
        const QString outputDir = QString::fromLocal8Bit(qgetenv("AMAZFISH_SCREENSHOT_DIR"));
        const QString shotCommand = QString::fromLocal8Bit(qgetenv("AMAZFISH_SCREENSHOT_COMMAND"));
        ScreenshotSteps* steps = new ScreenshotSteps(window, rootObject, outputDir, shotCommand);
        if (!steps->load(stepsFile)) {
            return 1;
        }
        steps->start();
    }

    int result = app->exec();
    // Delete the QML before daemonInterface goes away, so that its bindings do not see a null object.
#ifdef MER_EDITION_SAILFISH
    delete view;
#else
    delete engine;
#endif
    return result;
}
