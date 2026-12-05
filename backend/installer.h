#pragma once
#include <QObject>
#include <QString>
#include <QFutureWatcher>
#include "operationresult.h"
#include <QVariantMap>
#include <QUrl>

class Installer : public QObject {
    Q_OBJECT
public:
    explicit Installer(QObject *parent = nullptr);
    ~Installer() override;
    Q_INVOKABLE QString defaultInstallPath() const;
    Q_INVOKABLE void startInstall(const QString &destination, bool createDesktopShortcut);
    Q_INVOKABLE bool launchApplication();
    Q_INVOKABLE QString installPathFromFolder(const QUrl &folder) const;
    Q_INVOKABLE QVariantMap diskInformation(
        const QString &destination
    ) const;
signals:
    void progressChanged(int progress);
    void statusChanged(const QString &status);
    void completed();
    void failed(const QString &error);
private:
    QFutureWatcher<OperationResult> m_work;
    bool m_busy = false;
    QString m_executable;
};
