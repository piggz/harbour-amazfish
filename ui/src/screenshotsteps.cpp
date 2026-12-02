#include "screenshotsteps.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QIcon>
#include <QImage>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlError>
#include <QQmlExpression>
#include <QQuickWindow>
#include <QTextStream>
#include <QTimer>

ScreenshotSteps::ScreenshotSteps(QQuickWindow* window, QObject* rootObject, const QString& outputDir)
    : QObject(window)
    , m_window(window)
    , m_rootObject(rootObject)
    , m_outputDir(outputDir.isEmpty() ? QDir::currentPath() : outputDir)
{
}

bool ScreenshotSteps::load(const QString& stepsFile)
{
    QFile file(stepsFile);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "Screenshot steps: cannot open" << stepsFile;
        return false;
    }
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (!line.isEmpty() && !line.startsWith(QLatin1Char('#'))) {
            m_steps.append(line);
        }
    }
    return true;
}

void ScreenshotSteps::start()
{
    QDir().mkpath(m_outputDir);

    // Without a desktop session there is no icon theme, and Qt searches only :/icons.
    QIcon::setThemeSearchPaths(QIcon::themeSearchPaths() << QStringLiteral("/usr/share/icons"));
#if QT_VERSION >= QT_VERSION_CHECK(5, 12, 0)
    QIcon::setFallbackThemeName(QStringLiteral("breeze"));
#endif

    QTimer::singleShot(0, this, &ScreenshotSteps::runNextStep);
}

void ScreenshotSteps::runNextStep()
{
    if (m_next >= m_steps.size()) {
        QCoreApplication::exit(m_failed ? 1 : 0);
        return;
    }
    const QString line = m_steps.at(m_next);
    m_next++;

    const QString command = line.section(QLatin1Char(' '), 0, 0);
    const QString argument = line.section(QLatin1Char(' '), 1).trimmed();
    int delay = 0;

    if (command == QLatin1String("size")) {
        const int width = argument.section(QLatin1Char(' '), 0, 0).toInt();
        const int height = argument.section(QLatin1Char(' '), 1, 1).toInt();
        m_window->resize(width, height);
    } else if (command == QLatin1String("wait")) {
        delay = argument.toInt();
    } else if (command == QLatin1String("js")) {
        QQmlExpression expression(qmlContext(m_rootObject), m_rootObject, argument);
        expression.evaluate();
        if (expression.hasError()) {
            fail("js failed: " + argument + " " + expression.error().toString());
        }
    } else if (command == QLatin1String("shot")) {
        const QString path = m_outputDir + QLatin1Char('/') + argument + QLatin1String(".png");
        if (!m_window->grabWindow().save(path)) {
            fail("cannot save " + path);
        }
    } else {
        fail("unknown step: " + line);
    }

    QTimer::singleShot(delay, this, &ScreenshotSteps::runNextStep);
}

void ScreenshotSteps::fail(const QString& message)
{
    // The ui_screenshots test fails on this text.
    qWarning() << "Screenshot steps:" << message;
    m_failed = true;
}
