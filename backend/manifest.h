#pragma once

#include <QString>
#include <QList>

struct InstalledFile
{
    QString path;
    qint64 size = 0;
    QString sha256;
    QString platform;
    QString architecture;
    QString uninstaller;

    bool createDesktopShortcut = false;
    bool createStartMenuShortcut = false;
    bool removeSettingsByDefault = false;
};

class Manifest
{
public:
    QString productId;
    QString productName;
    QString publisher;
    QString version;
    QString executable;

    QList<InstalledFile> files;

    bool load(
        const QString &manifestPath,
        QString &error
    );
};