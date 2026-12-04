#pragma once
#include <QString>
#include <QStringList>

namespace FileSystem {
// Strict portable relative paths (forward slash only).
bool isSafeRelativePath(const QString &path);
bool isSafeProductId(const QString &id);
// Reject symlinks/junctions in existing path components.
bool safeAbsolutePath(const QString &path, QString &error);
bool resolveInside(const QString &root, const QString &relative,
                   QString &resolved, QString &error);
bool verifyFile(const QString &path, qint64 size, const QString &sha256,
                QString &error);
// Inventory of regular files, rejects links and special files.
bool listFiles(const QString &root, QStringList &files, QString &error);
}
