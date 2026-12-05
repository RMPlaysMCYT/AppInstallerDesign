#include "uninstaller.h"
#include "../helper/cleanup.h"
#include "installidentity.h"
#include "manifest.h"
#include "platform/platform.h"
#include <QCoreApplication>
#include <QMetaObject>
#include <QSet>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <exception>
#include <functional>

namespace {
using namespace InstallIdentity;
using Status = std::function<void(int, const QString &)>;
OperationResult uninstall(const QString &appPath, bool removeSettings, const Status &status) {
#ifndef Q_OS_WIN
    Q_UNUSED(appPath); Q_UNUSED(removeSettings); Q_UNUSED(status);
    return {"This development integration supports Windows only.", {}};
#else
    auto fail = [](const QString &e) -> OperationResult { return {e, {}}; };
    if (removeSettings) return fail("Settings removal is not implemented. Uncheck the option to preserve settings.");
    QString error;
    auto lock = acquireLock(error);
    if (!lock) return fail(error);
    const QString root = normalized(QDir(QFileInfo(appPath).absolutePath()).filePath(".."));
    if (QFileInfo(root).isRoot() || !FileSystem::safeAbsolutePath(root, error) ||
        !samePath(appPath, QDir(root).filePath(maintenanceExe)))
        return fail("Run maintenance/uninstall.exe from the registered installation directory.");
    QSettings registry(registryPath, QSettings::NativeFormat);
    registry.setFallbacksEnabled(false);
    registry.sync();
    if (registry.status() != QSettings::NoError ||
        !samePath(registry.value("InstallLocation").toString(), root))
        return fail("The running uninstaller does not match the registered installation.");
    const QString savedHash = registry.value("RMManifestSha256").toString();
    const QString manifestPath = QDir(root).filePath(manifestName);
    const QString actualHash = hashFile(manifestPath, error);
    if (savedHash.isEmpty() || actualHash.isEmpty() || savedHash != actualHash)
        return fail("Installation manifest is missing, modified, or unregistered. No files were removed.");
    Manifest manifest;
    if (!manifest.load(manifestPath, error)) return fail(error);
    if (manifest.productId != productId || manifest.executable != mainExe)
        return fail("Unexpected product identity in manifest.");
    status(5, "Checking installed files...");
    // Preflight every tracked file. A missing tracked file is allowed for retry;
    // modified files are not removed. Unknown files are never enumerated/deleted.
    bool hasSelf = false;
    for (const auto &item : manifest.files) {
        QString path;
        if (!FileSystem::resolveInside(root, item.path, path, error)) return fail(error);
        if (item.path == maintenanceExe) {
            hasSelf = true;
            if (!FileSystem::verifyFile(path, item.size, item.sha256, error)) return fail(error);
        } else if (QFileInfo::exists(path) && !FileSystem::verifyFile(path, item.size, item.sha256, error)) {
            return fail(error + "\nModified files are preserved. No application files were removed.");
        }
    }
    if (!hasSelf) return fail("Manifest does not list the running uninstaller.");
    // Remove only our known shortcut names, and only if their current target
    // still matches this installation. Leave unrelated/replaced shortcuts alone.
    status(20, "Removing application shortcuts...");
    const QString executable = QDir(root).filePath(mainExe);
    for (auto location : {QStandardPaths::ApplicationsLocation, QStandardPaths::DesktopLocation}) {
        const QString path = shortcutPath(location);
        if (path.isEmpty()) continue;
        const QFileInfo info(path);
        if (!info.exists() && !info.isSymLink()) continue;
        const QString parent = info.absolutePath();
        if (!FileSystem::safeAbsolutePath(parent, error)) return fail(error);
        // Qt exposes Windows .lnk shortcut targets through symLinkTarget().
        // If Qt cannot resolve a shortcut, preserve it rather than delete blindly.
        if (info.isSymLink() && !info.isJunction() && samePath(info.symLinkTarget(), executable)) {
            if (!QFile::remove(path)) return fail("Cannot remove shortcut: " + path);
        }
    }
    QSet<QString> parents;
    int count = 0;
    for (const auto &item : manifest.files) {
        if (Cleanup::isDeferredPath(item.path)) continue; // Running executable and app-local CRT.
        QString path;
        if (!FileSystem::resolveInside(root, item.path, path, error)) return fail(error);
        if (QFileInfo::exists(path)) {
            if (!FileSystem::verifyFile(path, item.size, item.sha256, error)) return fail(error);
            if (!QFile::remove(path))
                return fail("Cannot remove " + path + ". Close the application and retry. Some files may already have been removed.");
        }
        QString parent = QFileInfo(path).absolutePath();
        while (!samePath(parent, root) && parent.startsWith(root + '/', Qt::CaseInsensitive)) {
            parents.insert(parent);
            const QString next = QFileInfo(parent).absolutePath();
            if (next == parent) break;
            parent = next;
        }
        ++count;
        status(25 + count * 65 / qMax(1, static_cast<int>(manifest.files.size()) - 1), "Removing tracked files...");
    }
    // Remove only empty tracked directories; never recursively delete the root.
    QStringList dirs = parents.values();
    std::sort(dirs.begin(), dirs.end(), [](const QString &a, const QString &b) { return a.size() > b.size(); });
    for (const auto &dir : dirs) {
        if (FileSystem::safeAbsolutePath(dir, error)) QDir().rmdir(dir);
    }
    status(95, "Scheduling post-exit cleanup...");
    if (!Cleanup::schedule(root, manifest, error)) return fail(error);
    // Registration and manifest remain until the cleanup process finishes.
    return {{}, {}};
#endif
}
}

Uninstaller::Uninstaller(QObject *parent) : QObject(parent) {
    connect(&m_work, &QFutureWatcher<OperationResult>::finished, this, [this] {
        m_busy = false;
        try {
            const auto result = m_work.result();
            if (!result.error.isEmpty()) { emit failed(result.error); return; }
            emit progressChanged(100);
            emit statusChanged("Tracked files removed. Close the wizard to finish maintenance cleanup.");
            emit completed();
        } catch (const std::exception &e) { emit failed(QString::fromUtf8(e.what())); }
          catch (...) { emit failed("Uninstallation worker failed unexpectedly."); }
    });
}
Uninstaller::~Uninstaller() { m_work.waitForFinished(); }
void Uninstaller::startUninstall(bool removeSettings) {
    if (m_busy) return;
    m_busy = true;
    emit progressChanged(0);
    emit statusChanged("Preparing uninstallation...");
    const QString appPath = QCoreApplication::applicationFilePath();
    m_work.setFuture(QtConcurrent::run([this, appPath, removeSettings] {
        return uninstall(appPath, removeSettings, [this](int p, const QString &s) {
            QMetaObject::invokeMethod(this, [this, p, s] {
                if (m_busy) { emit statusChanged(s); emit progressChanged(p); }
            }, Qt::QueuedConnection);
        });
    }));
}
