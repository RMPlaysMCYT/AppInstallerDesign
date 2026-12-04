#pragma once

#include <QObject>
#include <QString>

class Uninstaller : public QObject
{
    Q_OBJECT

public:
    explicit Uninstaller(QObject *parent = nullptr);

    Q_INVOKABLE void startUninstall(bool removeSettings);

signals:
    void progressChanged(int progress);
    void statusChanged(const QString &status);
    void completed();
    void failed(const QString &error);
};