#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>

#include "backend/uninstaller.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    app.setOrganizationName("RMPlaysMC Studios");
    app.setApplicationName(
        "Addons Maker Ultimate Uninstaller"
    );

    Uninstaller uninstallerBackend;

    QQmlApplicationEngine engine;

    engine.rootContext()->setContextProperty(
        "uninstallerBackend",
        &uninstallerBackend
    );

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() {
            QCoreApplication::exit(-1);
        },
        Qt::QueuedConnection
    );

    engine.loadFromModule(
        "AppInstallerDesignContent",
        "UninstallerApp"
    );

    return app.exec();
}