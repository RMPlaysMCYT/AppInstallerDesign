#include "payloadarchive.h"
#include "filesystem.h"
#include "manifest.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QTemporaryDir>
#include <QSaveFile>
#include <QByteArray>

#include <archive.h>
#include <archive_entry.h>

#include <memory>
#include <string>

#ifndef ARCHIVE_VERSION_NUMBER
#error "Wrong archive.h detected. Check for a conflicting local header."
#endif

namespace PayloadArchive {
bool installVerified(const QString &archivePath, const QString &destination,
                     const QString &expectedProductId, QString &error, Status status,
                     const QString &requiredFile, const QString &expectedExecutable)
{
    error.clear();
    if (!FileSystem::isSafeProductId(expectedProductId)) { error = "Invalid expected product ID."; return false; }
    const QString dest = QDir::cleanPath(QDir::fromNativeSeparators(destination));
    if (!FileSystem::safeAbsolutePath(dest, error)) return false;
    const QFileInfo target(dest);
    if (target.exists() || target.isRoot()) { error = "Destination must be a new directory."; return false; }
    const QString parent = target.absolutePath();
    if (!QFileInfo(parent).isDir()) { error = "Destination parent must already exist."; return false; }
    QTemporaryDir staging(QDir(parent).filePath(".installer-stage-XXXXXX"));
    if (!staging.isValid()) { error = staging.errorString(); return false; }
    if (status) status(0, "Opening payload...");
    using Reader = std::unique_ptr<struct archive, decltype(&archive_read_free)>;
    Reader reader(archive_read_new(), &archive_read_free);
    if (!reader) { error = "Cannot allocate archive reader."; return false; }
    auto archiveError = [&]() {
        const char *msg = archive_error_string(reader.get());
        error = msg ? QString::fromUtf8(msg) : QStringLiteral("Archive error.");
        return false;
    };
    if (archive_read_support_filter_none(reader.get()) != ARCHIVE_OK ||
        archive_read_support_filter_gzip(reader.get()) != ARCHIVE_OK ||
        archive_read_support_format_zip(reader.get()) != ARCHIVE_OK ||
        archive_read_support_format_tar(reader.get()) != ARCHIVE_OK) return archiveError();
#ifdef Q_OS_WIN
    const std::wstring wide = QDir::toNativeSeparators(archivePath).toStdWString();
    if (archive_read_open_filename_w(reader.get(), wide.c_str(), 65536) != ARCHIVE_OK) return archiveError();
#else
    const QByteArray encoded = QFile::encodeName(archivePath);
    if (archive_read_open_filename(reader.get(), encoded.constData(), 65536) != ARCHIVE_OK) return archiveError();
#endif
    constexpr qint64 maxBytes = 8LL * 1024 * 1024 * 1024;
    constexpr int maxEntries = 100001;
    qint64 total = 0;
    int count = 0;
    QSet<QString> seen;
    struct archive_entry *entry = nullptr;
    int rc;
    while ((rc = archive_read_next_header(reader.get(), &entry)) == ARCHIVE_OK) {
        if (++count > maxEntries) { error = "Too many archive entries."; return false; }
        const char *name = archive_entry_pathname_utf8(entry);
        if (!name) { error = "Archive entry has no UTF-8 path."; return false; }
        QString relative = QString::fromUtf8(name);
        const auto type = archive_entry_filetype(entry);
        if (type == AE_IFDIR && relative.endsWith('/')) relative.chop(1);
        if (type != AE_IFREG && type != AE_IFDIR) { error = "Unsupported archive entry type."; return false; }
        if (archive_entry_symlink(entry) || archive_entry_hardlink(entry)) { error = "Archive links are not supported."; return false; }
        const QString key = relative.normalized(QString::NormalizationForm_C).toCaseFolded();
        if (seen.contains(key)) { error = "Duplicate archive entry: " + relative; return false; }
        seen.insert(key);
        QString output;
        if (!FileSystem::resolveInside(staging.path(), relative, output, error)) return false;
        if (type == AE_IFDIR) {
            if (!QDir().mkpath(output)) { error = "Cannot create directory: " + output; return false; }
            if (archive_read_data_skip(reader.get()) != ARCHIVE_OK) return archiveError();
            continue;
        }
        const qint64 size = archive_entry_size(entry);
        if (!archive_entry_size_is_set(entry) || size < 0 || size > maxBytes - total ||
            (relative == "install-manifest.json" && size > 64 * 1024 * 1024)) {
            error = "Archive exceeds size limit."; return false;
        }
        if (QFileInfo::exists(output) || !QDir().mkpath(QFileInfo(output).absolutePath())) {
            error = "Conflicting entry or inaccessible directory: " + relative; return false;
        }
        QSaveFile file(output);
        if (!file.open(QIODevice::WriteOnly)) { error = file.errorString(); return false; }
        char buffer[65536];
        qint64 written = 0;
        while (true) {
            const auto n = archive_read_data(reader.get(), buffer, sizeof buffer);
            if (n < 0) return archiveError();
            if (!n) break;
            if (n > size - written || file.write(buffer, n) != n) {
                error = "Archive size mismatch or write failure: " + relative; return false;
            }
            written += n;
        }
        if (written != size || !file.commit()) { error = "Incomplete archive file: " + relative; return false; }
#ifndef Q_OS_WIN
        QFile::Permissions perms = QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther;
        if (archive_entry_perm(entry) & 0100) perms |= QFile::ExeOwner;
        if (archive_entry_perm(entry) & 0010) perms |= QFile::ExeGroup;
        if (archive_entry_perm(entry) & 0001) perms |= QFile::ExeOther;
        if (!QFile::setPermissions(output, perms)) { error = "Cannot set file permissions: " + relative; return false; }
#endif
        total += written;
    }
    if (rc != ARCHIVE_EOF) return archiveError();
    if (archive_read_close(reader.get()) != ARCHIVE_OK) return archiveError();
    if (status) status(65, "Verifying extracted files...");
    Manifest manifest;
    const QString manifestPath = QDir(staging.path()).filePath("install-manifest.json");
    if (!manifest.load(manifestPath, error)) return false;
    if (manifest.productId != expectedProductId) { error = "Unexpected product ID."; return false; }
    if (!expectedExecutable.isEmpty() && manifest.executable != expectedExecutable) {
        error = "Unexpected main executable."; return false;
    }
    if (!requiredFile.isEmpty()) {
        bool found = false;
        for (const auto &item : manifest.files) if (item.path == requiredFile) { found = true; break; }
        if (!found) { error = "Missing required maintenance file: " + requiredFile; return false; }
    }
    QStringList actual;
    if (!FileSystem::listFiles(staging.path(), actual, error)) return false;
    QSet<QString> remaining(actual.begin(), actual.end());
    remaining.remove("install-manifest.json");
    for (const auto &item : manifest.files) {
        QString path;
        if (!remaining.remove(item.path)) { error = "Missing inventory entry: " + item.path; return false; }
        if (!FileSystem::resolveInside(staging.path(), item.path, path, error) ||
            !FileSystem::verifyFile(path, item.size, item.sha256, error)) return false;
    }
    if (!remaining.isEmpty()) { error = "Archive contains files not in manifest."; return false; }
#ifndef Q_OS_WIN
    if (!QFileInfo(QDir(staging.path()).filePath(manifest.executable)).isExecutable()) {
        error = "Main executable has no execute permission."; return false;
    }
#endif
    if (status) status(95, "Committing installation...");
    if (QFileInfo::exists(dest) || !FileSystem::safeAbsolutePath(dest, error) ||
        !QDir(parent).rename(QFileInfo(staging.path()).fileName(), target.fileName())) {
        if (error.isEmpty()) error = "Could not commit installation directory.";
        return false;
    }
    staging.setAutoRemove(false);
    if (status) status(100, "Files installed.");
    return true;
}
}
