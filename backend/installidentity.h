#pragma once
#include "filesystem.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QSettings>
#include <QStandardPaths>
#include <QLockFile>
#include <memory>

// This integration is deliberately product-specific and per-user on Windows.
namespace InstallIdentity {
inline const QString productId = QStringLiteral("com.rmplaysmc.addonsmaker");
inline const QString productName = QStringLiteral("Addons Maker Ultimate");
inline const QString mainExe = QStringLiteral("addons_maker_desktop.exe");
inline const QString maintenanceExe = QStringLiteral("maintenance/uninstall.exe");
inline const QString manifestName = QStringLiteral("install-manifest.json");
inline const QString registryPath = QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\") + productId;

inline QString normalized(const QString &path) {
    return QDir::cleanPath(QDir::fromNativeSeparators(path));
}
inline bool samePath(const QString &a, const QString &b) {
    if (a.isEmpty() || b.isEmpty()) return false;
    return normalized(a).compare(normalized(b), Qt::CaseInsensitive) == 0;
}
inline QString hashFile(const QString &path, QString &error) {
    if (!FileSystem::safeAbsolutePath(path, error)) return {};
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file)) {
        error = QStringLiteral("Cannot hash file: ") + path;
        return {};
    }
    return QString::fromLatin1(hash.result().toHex());
}
inline QString shortcutPath(QStandardPaths::StandardLocation location) {
    const QString base = QStandardPaths::writableLocation(location);
    if (base.isEmpty()) return {};
    return QDir(base).filePath(productName + QStringLiteral(".lnk"));
}
// Serialize our own install/remove processes. Never use this as a security boundary.
inline std::unique_ptr<QLockFile> acquireLock(QString &error) {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (base.isEmpty()) { error = "Cannot locate user data directory."; return {}; }
    const QString dir = QDir(base).filePath("RMPlaysMC Studios/InstallerLocks");
    if (!FileSystem::safeAbsolutePath(dir, error) || !QDir().mkpath(dir) ||
        !FileSystem::safeAbsolutePath(dir, error)) {
        if (error.isEmpty()) error = "Cannot create installer lock directory.";
        return {};
    }
    auto lock = std::make_unique<QLockFile>(QDir(dir).filePath(productId + ".lock"));
    lock->setStaleLockTime(0);
    if (!lock->tryLock(0)) { error = "Another installer or uninstaller is active."; return {}; }
    return lock;
}
}
