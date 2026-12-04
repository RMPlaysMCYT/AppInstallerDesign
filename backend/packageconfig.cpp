#include "packageconfig.h"
#include "filesystem.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

bool PackageConfig::load(const QString &path, QString &error)
{
    error.clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) { error = file.errorString(); return false; }
    QJsonParseError parse;
    const auto doc = QJsonDocument::fromJson(file.readAll(), &parse);
    if (parse.error != QJsonParseError::NoError || !doc.isObject()) {
        error = "Invalid package configuration: " + parse.errorString(); return false;
    }
    const auto obj = doc.object();
    if (obj.value("schemaVersion").toInt() != 1) { error = "Unsupported schema version."; return false; }
    PackageConfig c;
    c.productId = obj.value("productId").toString();
    c.productName = obj.value("productName").toString();
    c.publisher = obj.value("publisher").toString();
    c.version = obj.value("version").toString();
    c.framework = obj.value("framework").toString();
    c.platform = obj.value("platform").toString();
    c.architecture = obj.value("architecture").toString();
    const auto build = obj.value("build").toObject();
    c.projectPath = build.value("projectPath").toString();
    c.outputPath = build.value("outputPath").toString();
    c.projectFile = build.value("projectFile").toString();
    c.executable = build.value("executable").toString();
    c.selfContained = build.value("selfContained").toBool(true);
    const auto install = obj.value("installation").toObject();
    c.installDirectory = install.value("directory").toString();
    c.desktopShortcut = install.value("desktopShortcut").toBool(true);
    c.startMenuShortcut = install.value("startMenuShortcut").toBool(true);
    c.registerUninstaller = install.value("registerUninstaller").toBool(true);
    const auto uninstall = obj.value("uninstallation").toObject();
    c.removeSettingsByDefault = uninstall.value("removeSettingsByDefault").toBool(false);
    const auto branding = obj.value("branding").toObject();
    c.title = branding.value("title").toString(c.productName);
    c.subtitle = branding.value("subtitle").toString();
    c.logo = branding.value("logo").toString();
    if (!FileSystem::isSafeProductId(c.productId) || c.productName.trimmed().isEmpty() ||
        c.publisher.trimmed().isEmpty() || c.version.trimmed().isEmpty() ||
        !QStringList{"flutter", "avalonia", "prebuilt"}.contains(c.framework) ||
        !QStringList{"windows", "linux", "macos"}.contains(c.platform) ||
        !QStringList{"x64", "arm64"}.contains(c.architecture) ||
        !FileSystem::isSafeRelativePath(c.executable) ||
        c.projectPath.trimmed().isEmpty() ||
        (!c.outputPath.isEmpty() && !FileSystem::isSafeRelativePath(c.outputPath)) ||
        (c.framework == "flutter" && c.outputPath.isEmpty()) ||
        (c.framework == "avalonia" && !FileSystem::isSafeRelativePath(c.projectFile)) ||
        !FileSystem::isSafeRelativePath(c.installDirectory) ||
        (!c.logo.isEmpty() && !FileSystem::isSafeRelativePath(c.logo)) ||
        install.value("scope").toString() != "user" ||
        !uninstall.value("preserveUserProjects").toBool(false)) {
        error = "Invalid or incomplete product/build/installation configuration.";
        return false;
    }
    *this = c;
    return true;
}
