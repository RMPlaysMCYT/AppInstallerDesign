#include <QGuiApplication>
#include <QIcon>
#include <QCoreApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

#include "backend/installer.h"
#include <QtQml/QQmlExtensionPlugin>

Q_IMPORT_QML_PLUGIN(RmConstantsPlugin)
Q_IMPORT_QML_PLUGIN(RmUiPlugin)


int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/Installer.png")));

    app.setOrganizationName("RMPlaysMC Studios");
    app.setApplicationName("Addons Maker Ultimate Setup");

    QQuickStyle::setStyle("Basic");

    Installer installerBackend;

    QQmlApplicationEngine engine;

    engine.rootContext()->setContextProperty(
        "installerBackend",
        &installerBackend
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
        "App"
    );

    return app.exec();
}