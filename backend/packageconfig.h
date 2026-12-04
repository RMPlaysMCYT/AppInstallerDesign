#pragma once
#include <QString>

struct PackageConfig {
    QString productId, productName, publisher, version;
    QString framework, platform, architecture;
    QString projectPath, outputPath, projectFile, executable;
    QString installDirectory, title, subtitle, logo;
    bool selfContained = true;
    bool desktopShortcut = true, startMenuShortcut = true;
    bool registerUninstaller = true, removeSettingsByDefault = false;
    bool load(const QString &path, QString &error);
};
