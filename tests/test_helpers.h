#pragma once
#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>

inline QByteArray makeManifest(const QByteArray &contents = "test", const QString &path = "app.exe")
{
    QJsonObject entry{{"path", path}, {"size", contents.size()},
        {"sha256", QString::fromLatin1(QCryptographicHash::hash(contents, QCryptographicHash::Sha256).toHex())}};
    QJsonObject root{{"schemaVersion", 1}, {"productId", "com.example.app"},
        {"productName", "Example"}, {"publisher", "Example"}, {"version", "1.0"},
        {"executable", "app.exe"}, {"files", QJsonArray{entry}}};
    return QJsonDocument(root).toJson();
}
inline bool writeFile(const QString &path, const QByteArray &data)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(data) == data.size();
}
