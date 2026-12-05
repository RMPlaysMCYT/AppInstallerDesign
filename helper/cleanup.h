#pragma once
#include <QString>
#include <QStringList>
#include "../backend/manifest.h"

namespace Cleanup {
// Files used by the running uninstaller are removed only after it exits.
bool isDeferredPath(const QString &relative);
// Copies the verified uninstaller and its local CRT to a private temp folder.
// The copy runs in cleanup mode, not as another graphical uninstaller.
bool schedule(const QString &root, const Manifest &manifest, QString &error);
int run(const QStringList &args);
}
