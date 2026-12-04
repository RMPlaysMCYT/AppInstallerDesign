#include "uninstaller.h"

#include <QTimer>

Uninstaller::Uninstaller(QObject *parent)
    : QObject(parent)
{
}

void Uninstaller::startUninstall(bool removeSettings)
{
    emit statusChanged("Preparing uninstallation...");
    emit progressChanged(0);

    auto *timer = new QTimer(this);

    connect(
        timer,
        &QTimer::timeout,
        this,
        [this, timer, removeSettings, progress = 0]() mutable
        {
            progress += 5;

            emit progressChanged(progress);

            if (progress == 25) {
                emit statusChanged(
                    "Checking application files..."
                );
            }

            if (progress == 50) {
                emit statusChanged(
                    "Removing application files..."
                );
            }

            if (progress == 75 && removeSettings) {
                emit statusChanged(
                    "Removing application settings..."
                );
            }

            if (progress >= 100) {
                timer->stop();
                timer->deleteLater();

                emit statusChanged("Completed");
                emit completed();
            }
        }
    );

    timer->start(200);
}