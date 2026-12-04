#pragma once

#include <QObject>
#include <QString>

class Installer : public QObject
{
    Q_OBJECT

public:
    explicit Installer(QObject *parent = nullptr);

    Q_INVOKABLE QString defaultInstallPath() const;

    Q_INVOKABLE void startInstall(
        const QString &destination,
        bool createDesktopShortcut
    );

    Q_INVOKABLE bool launchApplication();

signals:
    void progressChanged(int progress);
    void statusChanged(const QString &status);
    void completed();
    void failed(const QString &error);
};