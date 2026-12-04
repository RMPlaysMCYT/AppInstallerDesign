#include "../backend/manifest.h"
#include "../backend/packageconfig.h"
#include "test_helpers.h"
#include <QtTest>
#include <QTemporaryDir>

class ManifestTest : public QObject {
    Q_OBJECT
private slots:
    void valid() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const auto path = dir.filePath("manifest.json");
        QVERIFY(writeFile(path, makeManifest()));
        Manifest manifest; QString error;
        QVERIFY2(manifest.load(path, error), qPrintable(error));
        QCOMPARE(manifest.files.size(), 1);
        QCOMPARE(manifest.executable, QString("app.exe"));
    }
    void unsafe() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const auto path = dir.filePath("manifest.json");
        QVERIFY(writeFile(path, makeManifest("test", "../outside.exe")));
        Manifest manifest; QString error;
        QVERIFY(!manifest.load(path, error));
    }
    void invalidAndDuplicate() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const auto path = dir.filePath("manifest.json");
        auto obj = QJsonDocument::fromJson(makeManifest()).object();
        auto files = obj.value("files").toArray();
        files.append(files.at(0)); obj["files"] = files;
        QVERIFY(writeFile(path, QJsonDocument(obj).toJson()));
        Manifest manifest; QString error;
        QVERIFY(!manifest.load(path, error));
        QVERIFY(writeFile(path, "not json"));
        QVERIFY(!manifest.load(path, error));
    }
    void config() {
        PackageConfig config; QString error;
        QVERIFY2(config.load(QStringLiteral(TEST_CONFIG_PATH), error), qPrintable(error));
        QCOMPARE(config.framework, QString("flutter"));
    }
};
QTEST_GUILESS_MAIN(ManifestTest)
#include "test_manifest.moc"
