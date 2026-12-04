#pragma once

#include <QString>

namespace Platform
{
    QString platformName();

    QString defaultInstallPath(
        const QString &productId
    );

    QString applicationsPath();

    QString desktopPath();

    bool launchApplication(
        const QString &executablePath
    );

    bool createShortcut(
        const QString &executablePath,
        const QString &shortcutPath
    );

    bool registerUninstaller(
        const QString &productId,
        const QString &productName,
        const QString &publisher,
        const QString &version,
        const QString &installPath,
        const QString &uninstallerPath
    );

    bool unregisterUninstaller(
        const QString &productId
    );
}