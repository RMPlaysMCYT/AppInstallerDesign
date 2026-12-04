#include "platform.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTextStream>

namespace Platform
{
    QString platformName()
    {
        return "linux";
    }

    QString defaultInstallPath(const QString &productId)
    {
        return QDir(QDir::homePath()).filePath(
            ".local/opt/" + productId
        );
    }

    QString applicationsPath()
    {
        return QDir(
            QStandardPaths::writableLocation(
                QStandardPaths::GenericDataLocation
            )
        ).filePath("applications");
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

        // This minimal implementation accepts ordinary
        // paths without special Desktop Entry characters.
        if (executablePath.contains('\n') ||
            executablePath.contains('\r') ||
            executablePath.contains('"') ||
            executablePath.contains('\\') ||
            executablePath.contains('$') ||
            executablePath.contains('`') ||
            executablePath.contains('%'))
            return false;

        QString path = shortcutPath;

        if (!path.endsWith(".desktop"))
            path += ".desktop";

        const QString name =
            QFileInfo(path).completeBaseName();

        if (name.contains('\n') || name.contains('\r'))
            return false;

        if (!QDir().mkpath(
                QFileInfo(path).absolutePath()))
            return false;

        QFile file(path);

        if (!file.open(
                QIODevice::WriteOnly |
                QIODevice::NewOnly |
                QIODevice::Text))
            return false;

        QTextStream stream(&file);

        stream << "[Desktop Entry]\n";
        stream << "Type=Application\n";
        stream << "Name=" << name << "\n";
        stream << "Exec=\"" << executablePath << "\"\n";
        stream << "Terminal=false\n";
        stream << "Categories=Utility;\n";

        stream.flush();

        const bool success =
            stream.status() == QTextStream::Ok;

        file.close();

        return success;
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
        Q_UNUSED(productName);
        Q_UNUSED(publisher);
        Q_UNUSED(version);
        Q_UNUSED(installPath);

        return createShortcut(
            uninstallerPath,
            QDir(applicationsPath()).filePath(
                productId + ".uninstall.desktop"
            )
        );
    }

    bool unregisterUninstaller(const QString &productId)
    {
        const QString path =
            QDir(applicationsPath()).filePath(
                productId + ".uninstall.desktop"
            );

        return !QFile::exists(path) || QFile::remove(path);
    }
}