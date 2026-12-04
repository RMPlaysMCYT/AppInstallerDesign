#include "filesystem.h"
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QRegularExpression>

namespace FileSystem {
bool isSafeRelativePath(const QString &path)
{
    if (path.isEmpty() || path.size() > 4096 || QDir::isAbsolutePath(path))
        return false;
    static const QRegularExpression forbidden(QStringLiteral(R"([\x00-\x1f\x7f<>:"\\|?*])"));
    static const QRegularExpression device(
        QStringLiteral(R"(^(CON|PRN|AUX|NUL|COM[1-9¹²³]|LPT[1-9¹²³])(?:\.|$))"),
        QRegularExpression::CaseInsensitiveOption);
    for (const QString &part : path.split('/')) {
        if (part.isEmpty() || part == "." || part == ".." ||
            part.endsWith('.') || part.endsWith(' ') ||
            forbidden.match(part).hasMatch() || device.match(part).hasMatch())
            return false;
    }
    return true;
}

bool isSafeProductId(const QString &id)
{
    static const QRegularExpression pattern(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9._-]{0,127}$"));
    return pattern.match(id).hasMatch() && isSafeRelativePath(id);
}

bool safeAbsolutePath(const QString &path, QString &error)
{
    if (!QDir::isAbsolutePath(path) || path.startsWith(":") ||
        QDir::cleanPath(path) != path || path.startsWith("//")) {
        error = "Expected a clean local absolute path: " + path;
        return false;
    }
    QString current = path;
    while (true) {
        const QFileInfo info(current);
        if (info.isSymLink() || info.isJunction()) {
            error = "Symbolic link or junction is not allowed: " + current;
            return false;
        }
        if (current != path && info.exists() && !info.isDir()) {
            error = "Parent is not a directory: " + current;
            return false;
        }
        const QString parent = info.absolutePath();
        if (parent == current) break;
        current = parent;
    }
    return true;
}

bool resolveInside(const QString &root, const QString &relative,
                   QString &resolved, QString &error)
{
    if (!isSafeRelativePath(relative)) {
        error = "Unsafe relative path: " + relative;
        return false;
    }
    if (!safeAbsolutePath(root, error) || !QFileInfo(root).isDir()) {
        if (error.isEmpty()) error = "Root is not a directory.";
        return false;
    }
    const QString path = QDir(root).filePath(relative);
    if (!safeAbsolutePath(path, error)) return false;
    resolved = path;
    return true;
}

bool verifyFile(const QString &path, qint64 size, const QString &sha256,
                QString &error)
{
    if (!safeAbsolutePath(path, error)) return false;
    const QFileInfo info(path);
    if (!info.isFile() || info.size() != size || size < 0) {
        error = "Missing file or incorrect size: " + path;
        return false;
    }
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file)) {
        error = "Cannot read file: " + path;
        return false;
    }
    if (QString::fromLatin1(hash.result().toHex()).compare(sha256, Qt::CaseInsensitive) != 0) {
        error = "SHA-256 mismatch: " + path;
        return false;
    }
    return true;
}

bool listFiles(const QString &root, QStringList &files, QString &error)
{
    files.clear();
    if (!safeAbsolutePath(root, error) || !QFileInfo(root).isDir()) {
        if (error.isEmpty()) error = "Root directory is missing.";
        return false;
    }
    QDirIterator it(root, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        const auto info = it.fileInfo();
        const QString relative = QDir(root).relativeFilePath(info.absoluteFilePath());
        if (info.isSymLink() || info.isJunction() || !isSafeRelativePath(relative) ||
            (!info.isDir() && !info.isFile())) {
            error = "Unsupported filesystem entry: " + relative;
            return false;
        }
        if (info.isFile()) files.append(relative);
    }
    files.sort();
    return true;
}
}
