#include "screenshotsteps.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QIcon>
#include <QImage>
#include <QJSEngine>
#include <QJSValue>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QProcess>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlError>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>

static const int pollInterval = 50;
static const int defaultTimeout = 5000;
static const int defaultHoldTime = 1500;
static const int dragSteps = 10;

ScreenshotSteps::ScreenshotSteps(QQuickWindow* window, QObject* rootObject, const QString& outputDir,
    const QString& shotCommand)
    : QObject(window)
    , m_window(window)
    , m_rootObject(rootObject)
    , m_outputDir(outputDir.isEmpty() ? QDir::currentPath() : outputDir)
    , m_shotCommand(shotCommand)
{
}

bool ScreenshotSteps::load(const QString& stepsFile)
{
    QFile file(stepsFile);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "Screenshot steps: cannot open" << stepsFile;
        return false;
    }
    // All lines are kept, so that the step number is the line number.
    m_lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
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

    // Without a window manager, as in xvfb-run, no window is active, so no item gets the key events of type and key.
    m_window->requestActivate();
    qmlEngine(m_rootObject)->rootContext()->setContextProperty(QStringLiteral("__steps"), this);
    QTimer::singleShot(0, this, &ScreenshotSteps::runNextStep);
}

QQuickItem* ScreenshotSteps::item(const QString& name)
{
    return findVisibleItem(m_window->contentItem(), name);
}

void ScreenshotSteps::runNextStep()
{
    while (m_index < m_lines.size()) {
        const QString line = m_lines.at(m_index).trimmed();
        m_index++;
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }
        qInfo().noquote() << QStringLiteral("step %1: %2").arg(m_index).arg(line);
        const QString command = line.section(QLatin1Char(' '), 0, 0);
        const QString argument = line.section(QLatin1Char(' '), 1).trimmed();
        runStep(command, argument);
        return;
    }
    QCoreApplication::exit(m_failed ? 1 : 0);
}

void ScreenshotSteps::runStep(const QString& command, const QString& argument)
{
    QVariant value;
    QString error;
    m_stepTimer.start();
    m_lastError.clear();

    if (command == QLatin1String("size")) {
        QList<int> numbers;
        if (readNumbers(argument, 2, &numbers)) {
            m_window->resize(numbers.at(0), numbers.at(1));
        } else {
            fail("size needs WIDTH HEIGHT");
        }
        stepDone();
    } else if (command == QLatin1String("wait")) {
        QTimer::singleShot(argument.toInt(), this, &ScreenshotSteps::stepDone);
    } else if (command == QLatin1String("waitfor") || command == QLatin1String("click")) {
        poll(command, argument);
    } else if (command == QLatin1String("expect")) {
        if (!evaluate(argument, &value, &error)) {
            fail(error);
        } else if (!isTrue(value)) {
            fail("expected true: " + argument + " is " + valueText(value));
        }
        stepDone();
    } else if (command == QLatin1String("js")) {
        if (!evaluate(argument, &value, &error)) {
            fail("js failed: " + argument + " " + error);
        }
        stepDone();
    } else if (command == QLatin1String("tap")) {
        QList<int> numbers;
        if (readNumbers(argument, 2, &numbers)) {
            click(QPointF(numbers.at(0), numbers.at(1)));
        } else {
            fail("tap needs X Y");
        }
        stepDone();
    } else if (command == QLatin1String("hold")) {
        QList<int> numbers;
        if (!readNumbers(argument, 2, &numbers) && !readNumbers(argument, 3, &numbers)) {
            fail("hold needs X Y [MS]");
            stepDone();
            return;
        }
        const QPointF position(numbers.at(0), numbers.at(1));
        const int duration = numbers.size() > 2 ? numbers.at(2) : defaultHoldTime;
        m_timestamp += 1000;
        sendMouse(QEvent::MouseButtonPress, position, Qt::LeftButton);
        QTimer::singleShot(duration, this, [this, position, duration]() {
            m_timestamp += duration;
            sendMouse(QEvent::MouseButtonRelease, position, Qt::NoButton);
            stepDone();
        });
    } else if (command == QLatin1String("drag")) {
        QList<int> numbers;
        if (!readNumbers(argument, 4, &numbers)) {
            fail("drag needs X1 Y1 X2 Y2");
            stepDone();
            return;
        }
        const QPointF from(numbers.at(0), numbers.at(1));
        const QPointF to(numbers.at(2), numbers.at(3));
        m_timestamp += 1000;
        sendMouse(QEvent::MouseButtonPress, from, Qt::LeftButton);
        for (int i = 1; i <= dragSteps; i++) {
            m_timestamp += 50;
            sendMouse(QEvent::MouseMove, from + (to - from) * i / dragSteps, Qt::LeftButton);
        }
        m_timestamp += 50;
        sendMouse(QEvent::MouseButtonRelease, to, Qt::NoButton);
        stepDone();
    } else if (command == QLatin1String("type")) {
        for (const QChar character : argument) {
            if (!sendKey(character.toUpper().unicode(), QString(character))) {
                break;
            }
        }
        stepDone();
    } else if (command == QLatin1String("key")) {
        int key = 0;
        QString text;
        if (argument == QLatin1String("Return")) {
            key = Qt::Key_Return;
            text = QStringLiteral("\r");
        } else if (argument == QLatin1String("Backspace")) {
            key = Qt::Key_Backspace;
            text = QStringLiteral("\b");
        } else if (argument == QLatin1String("Escape")) {
            key = Qt::Key_Escape;
            text = QStringLiteral("\x1b");
        } else if (argument == QLatin1String("Left")) {
            key = Qt::Key_Left;
        } else if (argument == QLatin1String("Right")) {
            key = Qt::Key_Right;
        } else if (argument == QLatin1String("Up")) {
            key = Qt::Key_Up;
        } else if (argument == QLatin1String("Down")) {
            key = Qt::Key_Down;
        }
        if (key == 0) {
            fail("unknown key: " + argument);
        } else {
            sendKey(key, text);
        }
        stepDone();
    } else if (command == QLatin1String("shot")) {
        const QString path = m_outputDir + QLatin1Char('/') + argument + QLatin1String(".png");
        if (!m_shotCommand.isEmpty()) {
            // A Silica window is transparent; the compositor draws the ambience behind it.
            if (QProcess::execute(m_shotCommand, QStringList() << path) != 0) {
                fail("screenshot command failed for " + path);
            }
        } else if (!m_window->grabWindow().save(path)) {
            fail("cannot save " + path);
        }
        stepDone();
    } else {
        fail("unknown step: " + command);
        stepDone();
    }
}

void ScreenshotSteps::stepDone()
{
    QTimer::singleShot(0, this, &ScreenshotSteps::runNextStep);
}

void ScreenshotSteps::fail(const QString& message)
{
    // The ui_screenshots test fails on this text.
    qWarning().noquote() << "Screenshot steps:" << message;
    m_failed = true;
}

// Checks the condition of waitfor or click again every pollInterval until it holds or the timeout runs out.
void ScreenshotSteps::poll(const QString& command, const QString& argument)
{
    // A number at the end is the timeout, unless an operator stands before it: "count === 1" has no timeout.
    QString expression = argument;
    int timeout = defaultTimeout;
    bool isNumber = false;
    const int lastNumber = argument.section(QLatin1Char(' '), -1).toInt(&isNumber);
    const QString beforeNumber = argument.section(QLatin1Char(' '), 0, -2).trimmed();
    if (command == QLatin1String("waitfor") && isNumber && !beforeNumber.isEmpty()
        && !QStringLiteral("=<>!+-*/%&|?:,(").contains(beforeNumber.at(beforeNumber.size() - 1))) {
        timeout = lastNumber;
        expression = beforeNumber;
    }

    if (command == QLatin1String("click")) {
        QQuickItem* found = findVisibleItem(m_window->contentItem(), argument);
        if (found) {
            click(found->mapToScene(QPointF(found->width() / 2, found->height() / 2)));
            stepDone();
            return;
        }
        m_lastError = "no visible item with the id or objectName " + argument;
    } else {
        QVariant value;
        QString error;
        if (evaluate(expression, &value, &error)) {
            if (isTrue(value)) {
                stepDone();
                return;
            }
            m_lastError = expression + " is " + valueText(value);
        } else {
            m_lastError = error;
        }
    }

    if (m_stepTimer.elapsed() > timeout) {
        fail("timeout after " + QString::number(timeout) + " ms: " + m_lastError);
        stepDone();
        return;
    }
    QTimer::singleShot(pollInterval, this, [this, command, argument]() { poll(command, argument); });
}

bool ScreenshotSteps::evaluate(const QString& expression, QVariant* value, QString* error)
{
    QQmlExpression qmlExpression(qmlContext(m_rootObject), m_rootObject, expression);
    *value = qmlExpression.evaluate();
    if (qmlExpression.hasError()) {
        *error = qmlExpression.error().toString();
        return false;
    }
    return true;
}

// The truth value of JavaScript, so that waitfor and expect accept numbers, strings and objects too.
bool ScreenshotSteps::isTrue(const QVariant& value)
{
    return qmlEngine(m_rootObject)->toScriptValue(value).toBool();
}

QString ScreenshotSteps::valueText(const QVariant& value)
{
    return qmlEngine(m_rootObject)->toScriptValue(value).toString();
}

// The objectName of the item, or its id in the QML file where the item is created. An id is found also inside
// another component, where the expressions of the steps cannot see it.
static bool hasName(QQuickItem* item, const QString& name)
{
    if (item->objectName() == name) {
        return true;
    }
    QQmlContext* context = qmlContext(item);
    return context && context->nameForObject(item) == name;
}

QQuickItem* ScreenshotSteps::findVisibleItem(QQuickItem* parent, const QString& name)
{
    const QList<QQuickItem*> children = parent->childItems();
    for (QQuickItem* child : children) {
        if (!child->isVisible()) {
            continue;
        }
        if (hasName(child, name) && child->width() > 0 && child->height() > 0) {
            return child;
        }
        QQuickItem* found = findVisibleItem(child, name);
        if (found) {
            return found;
        }
    }
    return nullptr;
}

// A press and a release at position, like QTest::mouseClick(). Each click gets a timestamp one second after the
// previous one, so that two clicks in a row are not taken as a double click.
void ScreenshotSteps::click(const QPointF& position)
{
    m_timestamp += 1000;
    sendMouse(QEvent::MouseButtonPress, position, Qt::LeftButton);
    m_timestamp += 50;
    sendMouse(QEvent::MouseButtonRelease, position, Qt::NoButton);
}

// Reads exactly count whole numbers separated by spaces.
bool ScreenshotSteps::readNumbers(const QString& argument, int count, QList<int>* numbers)
{
    numbers->clear();
    const QStringList words = argument.split(QLatin1Char(' '));
    for (const QString& word : words) {
        if (word.isEmpty()) {
            continue;
        }
        bool ok = false;
        numbers->append(word.toInt(&ok));
        if (!ok) {
            return false;
        }
    }
    return numbers->size() == count;
}

// One mouse event of the left button at a window position, with the timestamp m_timestamp.
void ScreenshotSteps::sendMouse(QEvent::Type type, const QPointF& position, Qt::MouseButtons buttons)
{
    const QPointF global = m_window->mapToGlobal(position.toPoint());
    const Qt::MouseButton button = type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
    QMouseEvent event(type, position, position, global, button, buttons, Qt::NoModifier);
    event.setTimestamp(m_timestamp);
    QCoreApplication::sendEvent(m_window, &event);
}

// Sends a key press and release to the window, which passes them to the item with active focus.
bool ScreenshotSteps::sendKey(int key, const QString& text)
{
    if (!m_window->activeFocusItem()) {
        fail("no item has active focus");
        return false;
    }
    QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier, text);
    QCoreApplication::sendEvent(m_window, &press);
    QKeyEvent release(QEvent::KeyRelease, key, Qt::NoModifier, text);
    QCoreApplication::sendEvent(m_window, &release);
    return true;
}
