#include "installer.h"
#include "platform/platform.h"

#include <QDir>
#include <QStandardPaths>

Installer::Installer(QObject *parent)
    : QObject(parent)
{
}

QString Installer::defaultInstallPath() const
{
    return Platform::defaultInstallPath(
        "com.rmplaysmc.addonsmaker"
    );
}

void Installer::startInstall(
    const QString &destination,
    bool createDesktopShortcut
)
{
    Q_UNUSED(createDesktopShortcut);

    if (destination.trimmed().isEmpty()) {
        emit failed("Installation directory is empty.");
        return;
    }

    emit statusChanged("Preparing installation...");
    emit progressChanged(0);

    // Implement archive extraction and verification here.

    emit failed("Installation engine is not implemented yet.");
}

bool Installer::launchApplication()
{
    // Implement launching the installed executable here.
    return false;
}

