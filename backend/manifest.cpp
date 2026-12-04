#include "manifest.h"

#include <QFile>
#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonDocument>

bool Manifest::load(
    const QString &manifestPath,
    QString &error
)
{
    files.clear();

    QFile file(manifestPath);

    if (!file.open(QIODevice::ReadOnly)) {
        error = file.errorString();
        return false;
    }

    QJsonParseError parseError;

    const QJsonDocument document =
        QJsonDocument::fromJson(
            file.readAll(),
            &parseError
        );

    if (parseError.error != QJsonParseError::NoError ||
        !document.isObject()) {

        error = "Invalid installation manifest.";
        return false;
    }

    const QJsonObject root = document.object();

    if (root.value("schemaVersion").toInt() != 1) {
        error = "Unsupported manifest version.";
        return false;
    }

    productId = root.value("productId").toString();
    productName = root.value("productName").toString();
    publisher = root.value("publisher").toString();
    version = root.value("version").toString();
    executable = root.value("executable").toString();

    if (productId.isEmpty() ||
        productName.isEmpty() ||
        executable.isEmpty() ||
        !root.value("files").isArray()) {

        error = "Incomplete manifest.";
        return false;
    }

    const QJsonArray entries =
        root.value("files").toArray();

    for (const auto &entry : entries) {

        const QJsonObject object = entry.toObject();

        InstalledFile installedFile;

        installedFile.path =
            QDir::fromNativeSeparators(
                object.value("path").toString()
            );

        installedFile.size =
            object.value("size").toInteger();

        installedFile.sha256 =
            object.value("sha256").toString();

        const QString cleanPath =
            QDir::cleanPath(installedFile.path);

        if (installedFile.path.isEmpty() ||
            QDir::isAbsolutePath(cleanPath) ||
            cleanPath == "." ||
            cleanPath == ".." ||
            cleanPath.startsWith("../") ||
            cleanPath.contains(':')) {

            error = "Unsafe manifest path.";
            files.clear();
            return false;
        }

        installedFile.path = cleanPath;

        files.append(installedFile);
    }

    return true;
}