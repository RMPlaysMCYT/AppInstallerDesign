#include "platform.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>

namespace Platform
{
    QString platformName()
    {
        return "windows";
    }

    QString defaultInstallPath(const QString &productId)
    {
        const QString base =
            QStandardPaths::writableLocation(
                QStandardPaths::GenericDataLocation
            );

        return QDir(base).filePath(
            "Programs/" + productId
        );
    }

    QString applicationsPath()
    {
        return QStandardPaths::writableLocation(
            QStandardPaths::ApplicationsLocation
        );
    }

    QString desktopPath()
    {
        return QStandardPaths::writableLocation(
            QStandardPaths::DesktopLocation
        );
    }

    bool launchApplication(const QString &executablePath)
    {
        return QProcess::startDetached(
            executablePath,
            {},
            QFileInfo(executablePath).absolutePath()
        );
    }

    bool createShortcut(
        const QString &executablePath,
        const QString &shortcutPath
    )
    {
        if (!QFileInfo::exists(executablePath))
            return false;

        if (!QDir().mkpath(
                QFileInfo(shortcutPath).absolutePath()))
            return false;

        QString path = shortcutPath;

        if (!path.endsWith(".lnk", Qt::CaseInsensitive))
            path += ".lnk";

        return QFile::link(executablePath, path);
    }

    bool registerUninstaller(
        const QString &productId,
        const QString &productName,
        const QString &publisher,
        const QString &version,
        const QString &installPath,
        const QString &uninstallerPath
    )
    {
        QSettings registry(
            "HKEY_CURRENT_USER\\Software\\Microsoft\\"
            "Windows\\CurrentVersion\\Uninstall\\" +
                productId,
            QSettings::NativeFormat
        );

        registry.setValue("DisplayName", productName);
        registry.setValue("Publisher", publisher);
        registry.setValue("DisplayVersion", version);

        registry.setValue(
            "InstallLocation",
            QDir::toNativeSeparators(installPath)
        );

        registry.setValue(
            "UninstallString",
            "\"" +
            QDir::toNativeSeparators(uninstallerPath) +
            "\""
        );

        registry.setValue("NoModify", 1);
        registry.setValue("NoRepair", 1);

        registry.sync();

        return registry.status() == QSettings::NoError;
    }

    bool unregisterUninstaller(const QString &productId)
    {
        QSettings registry(
            "HKEY_CURRENT_USER\\Software\\Microsoft\\"
            "Windows\\CurrentVersion\\Uninstall",
            QSettings::NativeFormat
        );

        registry.remove(productId);
        registry.sync();

        return registry.status() == QSettings::NoError;
    }
}