#include <QDir>
#include <QJSEngine>
#include <QJSValue>
#include <QQmlEngine>
#include <QtQml/qqml.h>
#include <QtQuickTest>

#include "amazfish.h"
#include "amazfishconfig.h"
#include "datasource.h"
#include "trackloader.h"

// Gives the QML tests the flavor and the list of component files in the app resources.
static QJSValue testResources(QQmlEngine* engine, QJSEngine* scriptEngine)
{
    Q_UNUSED(engine)
    const QStringList filter = QStringList() << "*.qml";
    QStringList files = QDir(":/qml/components").entryList(filter, QDir::Files);
    const QStringList platformFiles = QDir(":/qml/components/platform").entryList(filter, QDir::Files);
    for (const QString& file : platformFiles) {
        files.append("platform/" + file);
    }
    QJSValue resources = scriptEngine->newObject();
    resources.setProperty("flavor", QStringLiteral(FLAVOR));
    resources.setProperty("componentFiles", scriptEngine->toScriptValue(files));
    return resources;
}

int main(int argc, char** argv)
{
    qmlRegisterSingletonType("amazfish.tests", 1, 0, "TestResources", testResources);

    // The same types as in harbour-amazfish-ui.cpp
    qmlRegisterType<TrackLoader>("uk.co.piggz.amazfish", 1, 0, "TrackLoader");
    qmlRegisterUncreatableType<DataSource>("uk.co.piggz.amazfish", 1, 0, "DataSource",
        "Data Source type available only for enum datatypes");
    qmlRegisterUncreatableType<Amazfish>("uk.co.piggz.amazfish", 1, 0, "Amazfish",
        "Amazfish type available only for enum datatypes");
    qmlRegisterSingletonType<AmazfishConfig>("uk.co.piggz.amazfish", 1, 0, "AmazfishConfig",
        AmazfishConfig::qmlInstance);

    return quick_test_main(argc, argv, "amazfish", QUICK_TEST_SOURCE_DIR);
}
