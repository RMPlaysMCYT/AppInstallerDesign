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

        timer->setProperty("progress", 0);

        connect(timer, &QTimer::timeout, this,
                [this, timer, removeSettings]() {

            int progress =
                timer->property("progress").toInt() + 5;

            timer->setProperty("progress", progress);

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
        });

        timer->start(200);
    }