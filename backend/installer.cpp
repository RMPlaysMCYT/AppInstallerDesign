#include "installer.h"
#include "installidentity.h"
#include "payloadarchive.h"
#include "manifest.h"
#include "platform/platform.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QMetaObject>
#include <QtConcurrent/QtConcurrentRun>
#include <QByteArray>
#include <exception>
#include <QStorageInfo>
#include <QDir>
#include <QFileInfo>

#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <limits>

namespace {
using namespace InstallIdentity;
QStorageInfo volumeFor(QString path) {
    if (!QDir::isAbsolutePath(path)) return QStorageInfo();
    while (!QFileInfo(path).isDir()) {
        const QString parent = QFileInfo(path).absolutePath();
        if (parent == path) return QStorageInfo();
        path = parent;
    }
    QStorageInfo volume(path);
    volume.refresh();
    return volume;
}
QVariantMap storageCheck(const QString &input, const QString &appDir) {
    QVariantMap result{{"valid", false}, {"sufficient", false}};
    auto fail = [&](const QString &message) { result.insert("error", message); return result; };
    const QString path = normalized(input.trimmed());
    QString error;
    if (path.size() < 4 || path.at(1) != ':' || path.at(2) != '/' ||
        !path.at(0).isLetter() || !FileSystem::isSafeRelativePath(path.mid(3)) ||
        !FileSystem::safeAbsolutePath(path, error))
        return fail(error.isEmpty() ? QStringLiteral("Choose a new local drive directory.") : error);
    const bool embedded = QFile::exists(":/payload/application.tar");
#ifdef RM_EMBED_PAYLOAD
    if (!embedded) return fail("Embedded payload missing.");
#endif
    const QString archive = embedded ? QStringLiteral(":/payload/application.tar") : QDir(appDir).filePath("application.tar");
    const QString metadata = embedded ? QStringLiteral(":/payload/payload-info.json") : QDir(appDir).filePath("payload-info.json");
    QFile info(metadata);
    if (!info.open(QIODevice::ReadOnly) || info.size() > 65536) return fail("Payload size metadata unavailable. Rebuild the payload.");
    const auto doc = QJsonDocument::fromJson(info.readAll());
    const auto obj = doc.object();
    const qint64 installed = obj.value("installedBytes").toInteger(-1);
    const qint64 archiveBytes = obj.value("archiveBytes").toInteger(-1);
    const qint64 count = obj.value("fileCount").toInteger(-1);
    constexpr qint64 maxInstalled = 8LL * 1024 * 1024 * 1024;
    if (obj.value("schemaVersion").toInt() != 1 || installed <= 0 || installed > maxInstalled ||
        archiveBytes <= 0 || archiveBytes > 16LL * 1024 * 1024 * 1024 ||
        QFile(archive).size() != archiveBytes || count <= 0 || count > 100001)
        return fail("Invalid payload size metadata. Rebuild the payload.");
    const auto dest = volumeFor(path);
    if (!dest.isValid() || !dest.isReady() || dest.isReadOnly() || dest.bytesAvailable() < 0)
        return fail("Destination volume is unavailable or read-only.");
    // Logical file sizes plus a conservative allocation/metadata allowance.
    const qint64 reserve = 16LL * 1024 * 1024 + count * qMax<qint64>(4096, dest.blockSize());
    qint64 required = installed + reserve;
    qint64 tempRequired = 0, tempAvailable = 0;
    bool tempOk = true;
    if (embedded) {
        const auto temp = volumeFor(QDir::tempPath());
        if (!temp.isValid() || !temp.isReady() || temp.isReadOnly() || temp.bytesAvailable() < 0)
            return fail("Temporary volume unavailable.");
        const qint64 extra = archiveBytes + 16LL * 1024 * 1024;
        if (samePath(temp.rootPath(), dest.rootPath()) ||
            (!temp.device().isEmpty() && temp.device() == dest.device())) required += extra;
        else { tempRequired = extra; tempAvailable = temp.bytesAvailable(); tempOk = tempAvailable >= tempRequired; }
    }
    result = {{"valid", true}, {"sufficient", dest.bytesAvailable() >= required && tempOk},
              {"rootPath", dest.rootPath()}, {"installedBytes", installed},
              {"requiredBytes", required}, {"availableBytes", dest.bytesAvailable()},
              {"tempRequiredBytes", tempRequired}, {"tempAvailableBytes", tempAvailable},
              {"error", QString()}};
    if (!result.value("sufficient").toBool()) result.insert("error", "Insufficient estimated free space on destination or temporary drive.");
    return result;
}
}
QVariantMap Installer::diskInformation(const QString &destination) const {
    return storageCheck(destination, QCoreApplication::applicationDirPath());
}
QString Installer::installPathFromFolder(const QUrl &folder) const {
    if (!folder.isLocalFile()) return {};
    return QDir::toNativeSeparators(QDir(folder.toLocalFile()).filePath(InstallIdentity::productName));
}


namespace {
using namespace InstallIdentity;
OperationResult install(const QString &input, const QString &appDir, bool desktop,
                        const PayloadArchive::Status &status) {
#ifndef Q_OS_WIN
    Q_UNUSED(input); Q_UNUSED(appDir); Q_UNUSED(desktop); Q_UNUSED(status);
    return {"This development integration supports Windows only.", {}};
#else
    QString error;
    auto fail = [](const QString &e) -> OperationResult { return {e, {}}; };
    auto lock = acquireLock(error);
    if (!lock) return fail(error);
    const QString destination = normalized(input.trimmed());
    // Only local drive paths; reject relative, UNC, device and ambiguous names.
    if (destination.size() < 4 || destination.at(1) != ':' || destination.at(2) != '/' ||
        !destination.at(0).isLetter() || !FileSystem::isSafeRelativePath(destination.mid(3)) ||
        !FileSystem::safeAbsolutePath(destination, error))
        return fail(error.isEmpty() ? "Choose a new, local absolute installation directory." : error);
    if (QFileInfo::exists(destination)) return fail("Destination already exists. Choose a new directory.");
    QSettings registry(registryPath, QSettings::NativeFormat);
    registry.setFallbacksEnabled(false);
    registry.sync();
    if (registry.status() != QSettings::NoError) return fail("Cannot read uninstall registration.");
    if (!registry.allKeys().isEmpty()) return fail("An installation is already registered. Uninstall it first.");
    const QString startShortcut = shortcutPath(QStandardPaths::ApplicationsLocation);
    const QString desktopShortcut = shortcutPath(QStandardPaths::DesktopLocation);
    auto occupied = [](const QString &p) { const QFileInfo info(p); return info.exists() || info.isSymLink(); };
    if (startShortcut.isEmpty() || occupied(startShortcut) ||
        (desktop && (desktopShortcut.isEmpty() || occupied(desktopShortcut))))
        return fail("A requested shortcut already exists or its folder is unavailable.");
    const QString parent = QFileInfo(destination).absolutePath();
    if (!FileSystem::safeAbsolutePath(parent, error) || !QDir().mkpath(parent) ||
        !FileSystem::safeAbsolutePath(parent, error))
        return fail(error.isEmpty() ? "Cannot create installation parent directory." : error);

    const auto space = storageCheck(destination, appDir);
    if (!space.value("valid").toBool() || !space.value("sufficient").toBool())
        return fail(space.value("error").toString());
    status(2, "Locating payload...");
    QString payload = QDir(appDir).filePath("application.tar");
    // A resource is not a native file path that libarchive can open.
    // Stream it to a temporary file rather than reading the entire archive into RAM.
    QTemporaryDir temp;
    const QString resource = QStringLiteral(":/payload/application.tar");
#ifdef RM_EMBED_PAYLOAD
    if (!QFile::exists(resource)) return fail("Embedded payload resource is missing.");
#endif
    if (QFile::exists(resource)) {
        if (!temp.isValid()) return fail(temp.errorString());
        payload = temp.filePath("application.tar");
        QFile source(resource), output(payload);
        if (!source.open(QIODevice::ReadOnly) || !output.open(QIODevice::WriteOnly))
            return fail("Cannot open embedded payload or temporary output.");
        status(4, "Preparing embedded archive...");
        while (!source.atEnd()) {
            const QByteArray chunk = source.read(1024 * 1024);
            if (chunk.isEmpty() || output.write(chunk) != chunk.size())
                return fail("Cannot copy embedded payload.");
        }
        if (!output.flush() || output.error() != QFileDevice::NoError) return fail("Cannot flush payload.");
        output.close();
    } else if (!FileSystem::safeAbsolutePath(payload, error) || !QFileInfo(payload).isFile()) {
        return fail(error.isEmpty() ? "application.tar was not found beside setup.exe." : error);
    }
    if (!PayloadArchive::installVerified(payload, destination, productId, error,
        [&](int p, const QString &s) { status(5 + p * 85 / 100, s); }, maintenanceExe, mainExe))
        return fail(error);

    // The extraction engine has committed the directory at this point. If shell
    // integration fails, report the exact partial state rather than claim success.
    auto partial = [&](const QString &why) {
        return fail("Files were installed at " + destination + ". " + why +
                    " Do not reinstall over this directory. Review the registration and files first.");
    };
    status(92, "Registering application...");
    const QString manifestPath = QDir(destination).filePath(manifestName);
    Manifest manifest;
    if (!manifest.load(manifestPath, error)) return partial(error);
    const QString hash = hashFile(manifestPath, error);
    if (hash.isEmpty()) return partial(error);
    const QString executable = QDir(destination).filePath(manifest.executable);
    const QString uninstallExe = QDir(destination).filePath(maintenanceExe);
    if (!Platform::registerUninstaller(productId, productName, manifest.publisher,
                                       manifest.version, destination, uninstallExe))
        return partial("Windows uninstall registration failed.");
    registry.sync();
    if (registry.status() != QSettings::NoError ||
        !samePath(registry.value("InstallLocation").toString(), destination))
        return partial("Cannot verify Windows uninstall registration.");
    registry.setValue("RMManifestSha256", hash);
    registry.setValue("DisplayIcon", QDir::toNativeSeparators(executable));
    qint64 installedBytes = QFileInfo(manifestPath).size();
    for (const auto &file : manifest.files) installedBytes += file.size;
    registry.setValue("EstimatedSize", static_cast<quint32>((installedBytes + 1023) / 1024));
    registry.sync();
    if (registry.status() != QSettings::NoError) return partial("Cannot save manifest identity.");
    status(97, "Creating shortcuts...");
    if (occupied(startShortcut) || !Platform::createShortcut(executable, startShortcut))
        return partial("Start Menu shortcut creation failed.");
    if (desktop && (occupied(desktopShortcut) || !Platform::createShortcut(executable, desktopShortcut)))
        return partial("Desktop shortcut creation failed.");
    return {{}, executable};
#endif
}
}

Installer::Installer(QObject *parent) : QObject(parent) {
    connect(&m_work, &QFutureWatcher<OperationResult>::finished, this, [this] {
        m_busy = false;
        try {
            const auto result = m_work.result();
            if (!result.error.isEmpty()) { emit failed(result.error); return; }
            m_executable = result.executable;
            emit progressChanged(100);
            emit statusChanged("Installation completed.");
            emit completed();
        } catch (const std::exception &e) { emit failed(QString::fromUtf8(e.what())); }
          catch (...) { emit failed("Installation worker failed unexpectedly."); }
    });
}
Installer::~Installer() { m_work.waitForFinished(); }
QString Installer::defaultInstallPath() const {
    return Platform::defaultInstallPath(InstallIdentity::productId);
}
void Installer::startInstall(const QString &destination, bool desktop) {
    if (m_busy) return;
    m_busy = true;
    m_executable.clear();
    emit progressChanged(0);
    emit statusChanged("Preparing installation...");
    const QString appDir = QCoreApplication::applicationDirPath();
    m_work.setFuture(QtConcurrent::run([this, destination, appDir, desktop] {
        return install(destination, appDir, desktop, [this](int p, const QString &s) {
            QMetaObject::invokeMethod(this, [this, p, s] {
                if (m_busy) { emit statusChanged(s); emit progressChanged(p); }
            }, Qt::QueuedConnection);
        });
    }));
}
bool Installer::launchApplication() {
    QString error;
    return !m_busy && !m_executable.isEmpty() &&
           FileSystem::safeAbsolutePath(m_executable, error) && QFileInfo(m_executable).isFile() &&
           Platform::launchApplication(m_executable);
}
