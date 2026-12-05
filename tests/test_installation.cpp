#include "../backend/payloadarchive.h"
#include "test_helpers.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QFileInfo>
#include <archive.h>
#include <archive_entry.h>
#include <memory>

static bool makeTar(const QString &path, const QByteArray &payload, bool traversal = false)
{
    using Writer = std::unique_ptr<struct archive, decltype(&archive_write_free)>;
    Writer writer(archive_write_new(), &archive_write_free);
    if (!writer || archive_write_set_format_pax_restricted(writer.get()) != ARCHIVE_OK) return false;
#ifdef Q_OS_WIN
    if (archive_write_open_filename_w(writer.get(), path.toStdWString().c_str()) != ARCHIVE_OK) return false;
#else
    if (archive_write_open_filename(writer.get(), QFile::encodeName(path).constData()) != ARCHIVE_OK) return false;
#endif
    auto add = [&](const char *name, const QByteArray &data) {
        using Entry = std::unique_ptr<struct archive_entry, decltype(&archive_entry_free)>;
        Entry entry(archive_entry_new(), &archive_entry_free);
        if (!entry) return false;
        archive_entry_set_pathname(entry.get(), name);
        archive_entry_set_filetype(entry.get(), AE_IFREG);
        archive_entry_set_perm(entry.get(), 0755);
        archive_entry_set_size(entry.get(), data.size());
        return archive_write_header(writer.get(), entry.get()) == ARCHIVE_OK &&
            archive_write_data(writer.get(), data.constData(), data.size()) == data.size() &&
            archive_write_finish_entry(writer.get()) == ARCHIVE_OK;
    };
    return add(traversal ? "../escaped.exe" : "app.exe", payload) &&
        add("install-manifest.json", makeManifest()) && archive_write_close(writer.get()) == ARCHIVE_OK;
}
class InstallationTest : public QObject {
    Q_OBJECT
private slots:
    void installsAndRefusesOverwrite() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const auto root = QFileInfo(dir.path()).canonicalFilePath();
        const auto archive = root + "/app.tar", dest = root + "/installed";
        QVERIFY(makeTar(archive, "test"));
        QString error;
        QVERIFY2(PayloadArchive::installVerified(archive, dest, "com.example.app", error), qPrintable(error));
        QVERIFY(QFileInfo::exists(dest + "/app.exe"));
        QVERIFY(!PayloadArchive::installVerified(archive, dest, "com.example.app", error));
    }
    void rejectsMissingMaintenance() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const auto root = QFileInfo(dir.path()).canonicalFilePath();
        const auto archive = root + "/app.tar", dest = root + "/installed";
        QVERIFY(makeTar(archive, "test"));
        QString error;
        QVERIFY(!PayloadArchive::installVerified(archive, dest, "com.example.app", error,
                                               {}, "maintenance/uninstall.exe", "app.exe"));
        QVERIFY(!QFileInfo::exists(dest));
    }
    void rejectsUnexpectedExecutable() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const auto root = QFileInfo(dir.path()).canonicalFilePath();
        const auto archive = root + "/app.tar", dest = root + "/installed";
        QVERIFY(makeTar(archive, "test"));
        QString error;
        QVERIFY(!PayloadArchive::installVerified(archive, dest, "com.example.app", error,
                                               {}, {}, "wrong.exe"));
        QVERIFY(!QFileInfo::exists(dest));
    }
    void rejectsBadHash() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const auto root = QFileInfo(dir.path()).canonicalFilePath();
        const auto archive = root + "/app.tar", dest = root + "/installed";
        QVERIFY(makeTar(archive, "fail"));
        QString error;
        QVERIFY(!PayloadArchive::installVerified(archive, dest, "com.example.app", error));
        QVERIFY(!QFileInfo::exists(dest));
    }
    void rejectsTraversal() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const auto root = QFileInfo(dir.path()).canonicalFilePath();
        const auto archive = root + "/app.tar", dest = root + "/installed";
        QVERIFY(makeTar(archive, "test", true));
        QString error;
        QVERIFY(!PayloadArchive::installVerified(archive, dest, "com.example.app", error));
        QVERIFY(!QFileInfo::exists(root + "/escaped.exe"));
        QVERIFY(!QFileInfo::exists(dest));
    }
};
QTEST_GUILESS_MAIN(InstallationTest)
#include "test_installation.moc"
