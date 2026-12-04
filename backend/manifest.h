#pragma once
#include <QString>
#include <QList>

struct InstalledFile {
    QString path;
    qint64 size = 0;
    QString sha256;
};
class Manifest {
public:
    QString productId, productName, publisher, version, executable;
    QList<InstalledFile> files;
    bool load(const QString &manifestPath, QString &error);
};
