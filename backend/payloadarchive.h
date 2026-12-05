#pragma once
#include <QString>
#include <functional>

namespace PayloadArchive {
using Status = std::function<void(int, const QString &)>;
// Fresh install only. No overwriting existing directories or archive links.
// Call on a worker thread. The callback runs on that thread.
bool installVerified(const QString &archivePath, const QString &destination,
                     const QString &expectedProductId, QString &error,
                     Status status = {}, const QString &requiredFile = {},
                     const QString &expectedExecutable = {});
}
