#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QUrl>

#include "screenshotsteps.h"

// Shows the QML file given as the first argument and runs AMAZFISH_SCREENSHOT_STEPS on it, as the app does.
int main(int argc, char* argv[])
{
    QGuiApplication app(argc, argv);
    if (argc < 2) {
        return 2;
    }
    QQmlApplicationEngine engine;
    engine.load(QUrl::fromLocalFile(QString::fromLocal8Bit(argv[1])));
    if (engine.rootObjects().isEmpty()) {
        return 2;
    }
    QObject* rootObject = engine.rootObjects().at(0);
    QQuickWindow* window = qobject_cast<QQuickWindow*>(rootObject);
    ScreenshotSteps* steps = new ScreenshotSteps(window, rootObject,
        QString::fromLocal8Bit(qgetenv("AMAZFISH_SCREENSHOT_DIR")),
        QString::fromLocal8Bit(qgetenv("AMAZFISH_SCREENSHOT_COMMAND")));
    if (!steps->load(QString::fromLocal8Bit(qgetenv("AMAZFISH_SCREENSHOT_STEPS")))) {
        return 2;
    }
    steps->start();
    return app.exec();
}
