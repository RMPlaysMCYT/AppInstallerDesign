#include "platform.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

namespace Platform
{
    QString platformName()
    {
        return "macos";
    }

    QString defaultInstallPath(const QString &productId)
    {
        return QDir(QDir::homePath()).filePath("Applications/" + productId);
    }

    QString applicationsPath()
    {
        return QDir(QDir::homePath()).filePath("Applications");
    }

    QString desktopPath()
    {
        return QStandardPaths::writableLocation(
            QStandardPaths::DesktopLocation);
    }

    bool launchApplication(const QString &executablePath)
    {
        if (executablePath.endsWith(".app"))
        {
            return QProcess::startDetached(
                "/usr/bin/open",
                {executablePath});
        }

        return QProcess::startDetached(
            executablePath,
            {},
            QFileInfo(executablePath).absolutePath());
    }

    bool createShortcut(
        const QString &executablePath,
        const QString &shortcutPath)
    {
        if (!QFileInfo::exists(executablePath))
            return false;

        if (!QDir().mkpath(
                QFileInfo(shortcutPath).absolutePath()))
            return false;

        // Creates a symbolic link, not a Finder alias.
        return QFile::link(
            executablePath,
            shortcutPath);
    }

    bool registerUninstaller(
        const QString &productId,
        const QString &productName,
        const QString &publisher,
        const QString &version,
        const QString &installPath,
        const QString &uninstallerPath)
    {
        Q_UNUSED(productId);
        Q_UNUSED(productName);
        Q_UNUSED(publisher);
        Q_UNUSED(version);
        Q_UNUSED(installPath);

        // macOS has no Windows-style uninstall registry.
        return QFileInfo::exists(uninstallerPath);
    }

    bool unregisterUninstaller(const QString &productId)
    {
        Q_UNUSED(productId);

        return true;
    }
}