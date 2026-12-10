#include <QGuiApplication>
#include <QIcon>
#include <QCoreApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QtQml/QQmlExtensionPlugin>

#include "backend/uninstaller.h"
#include "helper/cleanup.h"
#include <cstring>


Q_IMPORT_QML_PLUGIN(RmConstantsPlugin)
Q_IMPORT_QML_PLUGIN(RmUiPlugin)

int main(int argc, char *argv[])
{
    if (argc > 1 && std::strcmp(argv[1], "--rm-cleanup") == 0) {
        QCoreApplication cleanupApp(argc, argv);
        return Cleanup::run(cleanupApp.arguments());
    }
    QGuiApplication app(argc, argv);
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/Uninstaller.png")));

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