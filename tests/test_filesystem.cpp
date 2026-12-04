#include "../backend/filesystem.h"
#include "test_helpers.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QFileInfo>

class FileSystemTest : public QObject {
    Q_OBJECT
private slots:
    void paths() {
        QVERIFY(FileSystem::isSafeRelativePath("data/flutter_assets/file.bin"));
        for (const QString &p : QStringList{"../a", "x/../a", "/tmp/a", "C:/a", "x\\a", "NUL.txt", "foo/", "a//b", "x:stream", "foo. ", ""})
            QVERIFY2(!FileSystem::isSafeRelativePath(p), qPrintable(p));
        QVERIFY(FileSystem::isSafeProductId("com.rmplaysmc.addonsmaker"));
        QVERIFY(!FileSystem::isSafeProductId("../other"));
    }
    void hash() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const auto root = QFileInfo(dir.path()).canonicalFilePath();
        QString path, error;
        QVERIFY2(FileSystem::resolveInside(root, "app.exe", path, error), qPrintable(error));
        QVERIFY(writeFile(path, "test"));
        const auto sha = QString::fromLatin1(QCryptographicHash::hash("test", QCryptographicHash::Sha256).toHex());
        QVERIFY2(FileSystem::verifyFile(path, 4, sha, error), qPrintable(error));
        QVERIFY(!FileSystem::verifyFile(path, 4, QString(64, '0'), error));
        QVERIFY(!FileSystem::resolveInside(root, "../outside", path, error));
    }
#ifndef Q_OS_WIN
    void symlink() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const auto root = QFileInfo(dir.path()).canonicalFilePath();
        QVERIFY(QFile::link(root, root + "/link"));
        QString path, error;
        QVERIFY(!FileSystem::resolveInside(root, "link/file", path, error));
    }
#endif
};
QTEST_GUILESS_MAIN(FileSystemTest)
#include "test_filesystem.moc"
