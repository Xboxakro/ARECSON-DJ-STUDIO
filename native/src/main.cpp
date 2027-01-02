#include "MainWindow.h"
#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QMessageLogContext>
#include <QStandardPaths>
#include <QTextStream>
#include <exception>
#include <mutex>
#include <cstdlib>
#include <memory>

namespace {
std::mutex crashLogMutex;

QString crashLogPath()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(base);
    return base + QLatin1String("/arecson-crash.log");
}

void appendCrashLog(const QString &message)
{
    const std::lock_guard<std::mutex> lock(crashLogMutex);
    QFile file(crashLogPath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
        return;
    QTextStream stream(&file);
    stream << QDateTime::currentDateTime().toString(Qt::ISODateWithMs)
           << "  " << message << Qt::endl;
}

void qtMessageHandler(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    const char *level = "DEBUG";
    switch (type) {
    case QtDebugMsg: level = "DEBUG"; break;
    case QtInfoMsg: level = "INFO"; break;
    case QtWarningMsg: level = "WARNING"; break;
    case QtCriticalMsg: level = "CRITICAL"; break;
    case QtFatalMsg: level = "FATAL"; break;
    }
    QString line = QString("[%1] %2").arg(QLatin1String(level), message);
    if (context.file)
        line += QString("  (%1:%2)").arg(QLatin1String(context.file)).arg(context.line);
    appendCrashLog(line);
    if (type == QtFatalMsg)
        std::abort();
}

void terminateHandler()
{
    QString detail = "Unhandled C++ exception / std::terminate";
    if (const std::exception_ptr current = std::current_exception()) {
        try {
            std::rethrow_exception(current);
        } catch (const std::exception &error) {
            detail += QString(": ") + QString::fromLocal8Bit(error.what());
        } catch (...) {
            detail += ": unknown exception type";
        }
    }
    appendCrashLog("[FATAL] " + detail);
    std::abort();
}
}

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("ARECSON DJ STUDIO PRO");
    QApplication::setOrganizationName("ARECSON");
    QApplication::setApplicationVersion("0.1.0");

    qInstallMessageHandler(qtMessageHandler);
    std::set_terminate(terminateHandler);
    appendCrashLog("=== Inicio ARECSON DJ STUDIO PRO ===");

    QFont font("Noto Sans", 10);
    app.setFont(font);

    try {
        // MainWindow embeds AudioEngine, whose fixed-size DSP buffers make the
        // object too large for the default 1 MB Windows main-thread stack.
        // Allocate the window on the heap to avoid STATUS_STACK_OVERFLOW at startup.
        auto window = std::make_unique<MainWindow>();
        window->show();
        return app.exec();
    } catch (const std::exception &error) {
        appendCrashLog(QString("[FATAL] Excepción durante el arranque: ") +
                       QString::fromLocal8Bit(error.what()));
        return EXIT_FAILURE;
    } catch (...) {
        appendCrashLog("[FATAL] Excepción desconocida durante el arranque.");
        return EXIT_FAILURE;
    }
}
