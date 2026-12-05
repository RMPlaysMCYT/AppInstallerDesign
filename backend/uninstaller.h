#pragma once
#include <QObject>
#include <QString>
#include <QFutureWatcher>
#include "operationresult.h"

class Uninstaller : public QObject {
    Q_OBJECT
public:
    explicit Uninstaller(QObject *parent = nullptr);
    ~Uninstaller() override;
    Q_INVOKABLE void startUninstall(bool removeSettings);
signals:
    void progressChanged(int progress);
    void statusChanged(const QString &status);
    void completed();
    void failed(const QString &error);
private:
    QFutureWatcher<OperationResult> m_work;
    bool m_busy = false;
};
