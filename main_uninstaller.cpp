#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QtQml/QQmlExtensionPlugin>

#include "backend/uninstaller.h"


Q_IMPORT_QML_PLUGIN(RmConstantsPlugin)
Q_IMPORT_QML_PLUGIN(RmUiPlugin)

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    app.setOrganizationName("RMPlaysMC Studios");
    app.setApplicationName(
        "Addons Maker Ultimate Uninstaller"
    );

    QQuickStyle::setStyle("Basic");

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