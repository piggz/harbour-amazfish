#ifndef SCREENSHOTSTEPS_H
#define SCREENSHOTSTEPS_H

#include <QObject>
#include <QStringList>

class QQuickWindow;

// For tests: runs the steps in a file one after another, then quits the app with 0, or 1 if a step failed.
// One step per line; empty lines and lines starting with # are ignored.
//   size WIDTH HEIGHT  resize the window
//   wait MS            wait before the next step
//   js EXPRESSION      evaluate a QML expression in the context of the root object, for example app.pages.push(...)
//   shot NAME          save the window to OUTPUT_DIR/NAME.png (default: the current directory)
class ScreenshotSteps : public QObject {
    Q_OBJECT

public:
    ScreenshotSteps(QQuickWindow* window, QObject* rootObject, const QString& outputDir);
    bool load(const QString& stepsFile);
    void start();

private:
    void runNextStep();
    void fail(const QString& message);

    QQuickWindow* m_window;
    QObject* m_rootObject;
    QString m_outputDir;
    QStringList m_steps;
    int m_next = 0;
    bool m_failed = false;
};

#endif // SCREENSHOTSTEPS_H
