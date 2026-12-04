#include "manifest.h"
#include "filesystem.h"
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>

bool Manifest::load(const QString &manifestPath, QString &error)
{
    error.clear();
    QFile file(manifestPath);
    if (!file.open(QIODevice::ReadOnly)) { error = file.errorString(); return false; }
    if (file.size() > 64 * 1024 * 1024) { error = "Manifest too large."; return false; }
    QJsonParseError parse;
    const auto doc = QJsonDocument::fromJson(file.readAll(), &parse);
    if (parse.error != QJsonParseError::NoError || !doc.isObject()) {
        error = "Invalid manifest JSON."; return false;
    }
    const auto root = doc.object();
    Manifest next;
    next.productId = root.value("productId").toString();
    next.productName = root.value("productName").toString();
    next.publisher = root.value("publisher").toString();
    next.version = root.value("version").toString();
    next.executable = root.value("executable").toString();
    if (root.value("schemaVersion").toInt() != 1 ||
        !FileSystem::isSafeProductId(next.productId) || next.productName.trimmed().isEmpty() ||
        next.publisher.trimmed().isEmpty() || next.version.trimmed().isEmpty() ||
        !FileSystem::isSafeRelativePath(next.executable) || !root.value("files").isArray()) {
        error = "Invalid manifest metadata."; return false;
    }
    const auto entries = root.value("files").toArray();
    if (entries.isEmpty() || entries.size() > 100000) { error = "Invalid file count."; return false; }
    static const QRegularExpression hashPattern(QStringLiteral("^[0-9a-fA-F]{64}$"));
    QSet<QString> paths;
    bool hasExecutable = false;
    for (const auto &entry : entries) {
        const auto object = entry.toObject();
        InstalledFile item;
        item.path = object.value("path").toString();
        item.size = object.value("size").toInteger(-1);
        item.sha256 = object.value("sha256").toString();
        const QString key = item.path.normalized(QString::NormalizationForm_C).toCaseFolded();
        if (!entry.isObject() || !FileSystem::isSafeRelativePath(item.path) ||
            item.size < 0 || !hashPattern.match(item.sha256).hasMatch() ||
            key == "install-manifest.json" || paths.contains(key)) {
            error = "Invalid or duplicate manifest entry: " + item.path; return false;
        }
        paths.insert(key);
        if (item.path == next.executable) hasExecutable = true;
        next.files.append(item);
    }
    if (!hasExecutable) { error = "Executable is not listed in manifest."; return false; }
    *this = next;
    return true;
}
