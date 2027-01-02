#ifndef SCREENSHOTSTEPS_H
#define SCREENSHOTSTEPS_H

#include <QElapsedTimer>
#include <QEvent>
#include <QList>
#include <QObject>
#include <QPointF>
#include <QStringList>
#include <QVariant>

class QQuickItem;
class QQuickWindow;

// For tests: runs the steps in a file one after another, then quits the app with 0, or 1 if a step failed.
// A failed step prints "Screenshot steps: " and the reason; the next steps still run.
// One step per line; empty lines and lines starting with # are ignored. Expressions are QML expressions evaluated
// in the context of the root object, so its ids and properties are visible. __steps.item(NAME) in an expression
// gives the first visible item with this id or objectName, also inside other QML files, e.g.
// expect __steps.item("nameField").text === "Bip".
//   size WIDTH HEIGHT           resize the window
//   wait MS                     wait MS milliseconds
//   waitfor EXPR [TIMEOUT_MS]   wait until EXPR is true; fail after TIMEOUT_MS (default 5000). A number at the end
//                               is the timeout unless an operator stands before it: "count > 5" has none
//   expect EXPR                 fail when EXPR is false; prints the value
//   js EXPR                     evaluate EXPR, for example app.pages.push(...)
//   click NAME                  wait until the item with this id or objectName is visible, then click its center
//   tap X Y                     click at window coordinates
//   hold X Y [MS]               press at window coordinates and release after MS (default 1500), for press and hold
//   drag X1 Y1 X2 Y2            press at X1 Y1, move to X2 Y2 in ten steps, release: a swipe or a slow scroll
//   type TEXT                   send the key presses of TEXT to the focused item
//   key NAME                    send one key: Return, Backspace, Escape, Left, Right, Up or Down
//   shot NAME                   save the window to OUTPUT_DIR/NAME.png (default: the current directory); with a
//                               shot command, run that command with the path instead (a compositor screenshot)
class ScreenshotSteps : public QObject {
    Q_OBJECT

public:
    ScreenshotSteps(QQuickWindow* window, QObject* rootObject, const QString& outputDir, const QString& shotCommand);
    bool load(const QString& stepsFile);
    void start();

    Q_INVOKABLE QQuickItem* item(const QString& name);

private:
    void runNextStep();
    void runStep(const QString& command, const QString& argument);
    void stepDone();
    void fail(const QString& message);
    void poll(const QString& command, const QString& argument);
    bool evaluate(const QString& expression, QVariant* value, QString* error);
    bool isTrue(const QVariant& value);
    QString valueText(const QVariant& value);
    QQuickItem* findVisibleItem(QQuickItem* parent, const QString& name);
    void click(const QPointF& position);
    bool readNumbers(const QString& argument, int count, QList<int>* numbers);
    void sendMouse(QEvent::Type type, const QPointF& position, Qt::MouseButtons buttons);
    bool sendKey(int key, const QString& text);

    QQuickWindow* m_window;
    QObject* m_rootObject;
    QString m_outputDir;
    QString m_shotCommand;
    QStringList m_lines;
    int m_index = 0;
    bool m_failed = false;
    QElapsedTimer m_stepTimer;
    QString m_lastError;
    ulong m_timestamp = 0;
};

#endif // SCREENSHOTSTEPS_H
