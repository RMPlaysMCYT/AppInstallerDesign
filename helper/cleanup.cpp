#include "cleanup.h"
#include "../backend/installidentity.h"
#include "../backend/platform/platform.h"
#include <QCoreApplication>
#include <QProcess>
#include <QTemporaryDir>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace Cleanup {
using namespace InstallIdentity;
bool isDeferredPath(const QString &relative) {
    if (relative == maintenanceExe) return true;
    static const QRegularExpression crt(QStringLiteral(
        R"(^maintenance/(msvcp140(?:_[0-9]+|_atomic_wait|_codecvt_ids)?|vcruntime140(?:_[0-9]+|_threads)?|concrt140|vccorlib140)\.dll$)"),
        QRegularExpression::CaseInsensitiveOption);
    return crt.match(relative).hasMatch();
}
#ifdef Q_OS_WIN
namespace {
quint64 creationTime(HANDLE handle) {
    FILETIME created{}, exited{}, kernel{}, user{};
    if (!GetProcessTimes(handle, &created, &exited, &kernel, &user)) return 0;
    return (quint64(created.dwHighDateTime) << 32) | created.dwLowDateTime;
}
bool waitForParent(DWORD pid, quint64 expected, QString &error) {
    HANDLE process = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) {
        if (GetLastError() == ERROR_INVALID_PARAMETER) return true; // already exited
        error = "Cannot open original uninstaller process."; return false;
    }
    const bool same = creationTime(process) == expected;
    const DWORD result = same ? WaitForSingleObject(process, INFINITE) : WAIT_FAILED;
    CloseHandle(process);
    if (result != WAIT_OBJECT_0) { error = "Cannot verify original uninstaller exit."; return false; }
    return true;
}
int report(const QString &message, bool failed) {
    QFile log(QDir(QCoreApplication::applicationDirPath()).filePath("cleanup.log"));
    if (log.open(QIODevice::WriteOnly | QIODevice::Append)) {
        log.write(message.toUtf8()); log.write("\n");
    }
    if (failed) {
        const QString full = message + "\n\nCleanup log: " + QDir::toNativeSeparators(log.fileName());
        MessageBoxW(nullptr, reinterpret_cast<LPCWSTR>(full.utf16()), L"Addons Maker Ultimate cleanup", MB_OK | MB_ICONERROR);
    }
    return failed ? 1 : 0;
}
}
#endif
bool schedule(const QString &root, const Manifest &manifest, QString &error) {
#ifndef Q_OS_WIN
    Q_UNUSED(root); Q_UNUSED(manifest); error = "Cleanup is Windows-only."; return false;
#else
    const quint64 created = creationTime(GetCurrentProcess());
    if (!created) { error = "Cannot identify original process."; return false; }
    QTemporaryDir temp(QDir(QDir::tempPath()).filePath("RMAddonsMakerCleanup-XXXXXX"));
    if (!temp.isValid() || !FileSystem::safeAbsolutePath(temp.path(), error)) {
        if (error.isEmpty()) error = "Cannot create cleanup directory."; return false;
    }
    QString copyExe;
    for (const auto &file : manifest.files) {
        if (!isDeferredPath(file.path)) continue;
        QString source;
        if (!FileSystem::resolveInside(root, file.path, source, error)) return false;
        if (file.path != maintenanceExe && !QFileInfo::exists(source)) continue;
        if (!FileSystem::verifyFile(source, file.size, file.sha256, error)) return false;
        const QString target = temp.filePath(QFileInfo(source).fileName());
        if (!QFile::copy(source, target) || !FileSystem::verifyFile(target, file.size, file.sha256, error)) {
            if (error.isEmpty()) error = "Cannot copy cleanup executable/runtime."; return false;
        }
        if (file.path == maintenanceExe) copyExe = target;
    }
    if (copyExe.isEmpty()) { error = "No verified cleanup executable."; return false; }
    const QStringList args{QStringLiteral("--rm-cleanup"), root,
        QString::number(GetCurrentProcessId()), QString::number(created)};
    if (!QProcess::startDetached(copyExe, args, temp.path())) {
        error = "Cannot launch cleanup process. Retry uninstallation."; return false;
    }
    temp.setAutoRemove(false);
    return true;
#endif
}
int run(const QStringList &args) {
#ifndef Q_OS_WIN
    Q_UNUSED(args); return 1;
#else
    if (args.size() != 5) return report("Invalid cleanup arguments.", true);
    bool pidOk = false, timeOk = false;
    const DWORD pid = args.at(3).toUInt(&pidOk);
    const quint64 created = args.at(4).toULongLong(&timeOk);
    if (!pidOk || !timeOk || !pid || !created || pid == GetCurrentProcessId()) return report("Invalid original process identity.", true);
    QString error;
    if (!waitForParent(pid, created, error)) return report(error, true);
    auto lock = acquireLock(error);
    if (!lock) return report(error, true);
    const QString root = normalized(args.at(2));
    const QString self = normalized(QCoreApplication::applicationFilePath());
    if (root.size() < 4 || root.at(1) != ':' || root.at(2) != '/' ||
        !FileSystem::isSafeRelativePath(root.mid(3)) || !FileSystem::safeAbsolutePath(root, error) ||
        self.startsWith(root + '/', Qt::CaseInsensitive) || QFileInfo(root).isRoot())
        return report("Unsafe cleanup location.", true);
    QSettings registry(registryPath, QSettings::NativeFormat);
    registry.setFallbacksEnabled(false); registry.sync();
    if (registry.status() != QSettings::NoError || !samePath(registry.value("InstallLocation").toString(), root))
        return report("Cleanup installation registration changed.", true);
    const QString manifestPath = QDir(root).filePath(manifestName);
    const QString savedHash = registry.value("RMManifestSha256").toString();
    if (savedHash.isEmpty() || hashFile(manifestPath, error) != savedHash)
        return report("Cleanup manifest identity mismatch.", true);
    Manifest manifest;
    if (!manifest.load(manifestPath, error) || manifest.productId != productId || manifest.executable != mainExe)
        return report("Invalid cleanup manifest: " + error, true);
    bool selfVerified = false;
    QSet<QString> dirs;
    QStringList deferred;
    for (const auto &file : manifest.files) {
        QString target;
        if (!FileSystem::resolveInside(root, file.path, target, error)) return report(error, true);
        if (file.path == maintenanceExe) {
            if (!FileSystem::verifyFile(self, file.size, file.sha256, error)) return report(error, true);
            selfVerified = true;
        }
        if (QFileInfo::exists(target)) {
            if (!isDeferredPath(file.path)) return report("Tracked application file remains: " + target, true);
            if (!FileSystem::verifyFile(target, file.size, file.sha256, error)) return report(error, true);
            deferred.append(target);
        }
        QString dir = QFileInfo(target).absolutePath();
        while (!samePath(dir, root) && dir.startsWith(root + '/', Qt::CaseInsensitive)) {
            dirs.insert(dir);
            const QString parent = QFileInfo(dir).absolutePath();
            if (parent == dir) break;
            dir = parent;
        }
    }
    if (!selfVerified) return report("Cleanup executable not in manifest.", true);
    // Remove the original uninstaller last among the deferred files.
    const QString original = QDir(root).filePath(maintenanceExe);
    std::stable_sort(deferred.begin(), deferred.end(), [&](const QString &a, const QString &b) {
        return !samePath(a, original) && samePath(b, original);
    });
    for (const auto &target : deferred) {
        if (!FileSystem::safeAbsolutePath(target, error) || !QFile::remove(target))
            return report("Cannot remove maintenance file: " + target, true);
    }
    if (hashFile(manifestPath, error) != savedHash || !QFile::remove(manifestPath))
        return report("Cannot remove installation manifest.", true);
    auto ordered = dirs.values();
    std::sort(ordered.begin(), ordered.end(), [](const QString &a, const QString &b) { return a.size() > b.size(); });
    for (const auto &dir : ordered)
        if (FileSystem::safeAbsolutePath(dir, error)) QDir().rmdir(dir);
    if (FileSystem::safeAbsolutePath(root, error)) QDir().rmdir(root);
    if (!Platform::unregisterUninstaller(productId)) return report("Files removed; Windows registration cleanup failed.", true);
    return report(QFileInfo::exists(root) ? "Cleanup finished. Non-empty directories/user files preserved at: " + root : "Cleanup finished. Installation directory removed.", false);
#endif
}
}
