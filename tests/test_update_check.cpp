/*
 * Copyright (c) 2026 Meltytech, LLC
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "updatecheck.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

static QByteArray release(const QString &tag,
                          const QString &page = QStringLiteral(
                              "https://github.com/Foxlith/Shotcut-AI/releases/tag/v26.12.7.40"),
                          const QString &installer = QStringLiteral(
                              "https://github.com/Foxlith/Shotcut-AI/releases/download/v26.12.7.40/"
                              "Shotcut-AI-Setup.exe"))
{
    return QStringLiteral(
               "{\"tag_name\": \"%1\", \"html_url\": \"%2\", \"draft\": false, "
               "\"prerelease\": false, \"body\": \"- Export from the AI\", \"assets\": ["
               "{\"name\": \"Shotcut-AI-windows-x64.zip\", \"size\": 1, "
               "\"browser_download_url\": "
               "\"https://github.com/Foxlith/Shotcut-AI/releases/download/x.zip\"}, "
               "{\"name\": \"Shotcut-AI-Setup.exe\", \"size\": 153324773, "
               "\"digest\": "
               "\"sha256:DB8AE02E8E14435E7903981312B9F057C875AA15D4B56744591526DE996B888D\", "
               "\"browser_download_url\": \"%3\"}]}")
        .arg(tag, page, installer)
        .toUtf8();
}

class TestUpdateCheck : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { qunsetenv("SHOTCUT_AI_UPDATE_URL"); }

    void defaultAddress()
    {
        QCOMPARE(UpdateCheck::releasesUrl().toString(),
                 QStringLiteral("https://api.github.com/repos/Foxlith/Shotcut-AI/releases/latest"));
    }

    void readsTheLatestRelease()
    {
        const auto latest = UpdateCheck::parseRelease(release("v26.12.7.40"));
        QVERIFY(latest.isValid());
        QCOMPARE(latest.version, QStringLiteral("26.12.7.40"));
        QCOMPARE(latest.installer.fileName(), QStringLiteral("Shotcut-AI-Setup.exe"));
        QCOMPARE(latest.installerSize, qint64(153324773));
        QCOMPARE(latest.sha256,
                 QByteArray("db8ae02e8e14435e7903981312b9f057c875aa15d4b56744591526de996b888d"));
        QCOMPARE(latest.notes, QStringLiteral("- Export from the AI"));
    }

    void comparesVersions_data()
    {
        QTest::addColumn<QString>("current");
        QTest::addColumn<QString>("latest");
        QTest::addColumn<bool>("newer");
        QTest::newRow("later run") << "26.12.6.9"
                                   << "26.12.6.25" << true;
        QTest::newRow("later day") << "26.12.6.25"
                                   << "26.12.7.3" << true;
        QTest::newRow("same") << "26.12.6.25"
                              << "26.12.6.25" << false;
        QTest::newRow("older") << "26.12.7.3"
                               << "26.12.6.25" << false;
        QTest::newRow("three parts") << "26.12.6"
                                     << "26.12.6.1" << true;
        QTest::newRow("development") << "adhoc"
                                     << "26.12.6.1" << false;
        QTest::newRow("bad tag") << "26.12.6"
                                 << "latest" << false;
    }

    void comparesVersions()
    {
        QFETCH(QString, current);
        QFETCH(QString, latest);
        QFETCH(bool, newer);
        QCOMPARE(UpdateCheck::isNewer(current, latest), newer);
    }

    void rejectsUntrustedAddresses()
    {
        // A page or installer outside GitHub, or over http, is never used.
        QVERIFY(
            !UpdateCheck::parseRelease(release("v26.12.7.40", "https://example.com/x")).isValid());
        QVERIFY(!UpdateCheck::parseRelease(
                     release("v26.12.7.40",
                             "http://github.com/Foxlith/Shotcut-AI/releases/tag/v26.12.7.40"))
                     .isValid());
        const auto latest = UpdateCheck::parseRelease(
            release("v26.12.7.40",
                    "https://github.com/Foxlith/Shotcut-AI/releases/tag/v26.12.7.40",
                    "https://evil.example.com/Shotcut-AI-Setup.exe"));
        QVERIFY(latest.isValid());
        QVERIFY(latest.installer.isEmpty());
        QVERIFY(UpdateCheck::isTrustedUrl(
            QUrl("https://objects.githubusercontent.com/github-production-release-asset/x")));
        QVERIFY(!UpdateCheck::isTrustedUrl(QUrl("https://github.com.evil.example/x")));
    }

    void ignoresDraftsAndBrokenAnswers()
    {
        auto draft = release("v26.12.7.40");
        draft.replace("\"draft\": false", "\"draft\": true");
        QVERIFY(!UpdateCheck::parseRelease(draft).isValid());
        QVERIFY(!UpdateCheck::parseRelease(QByteArray("not json")).isValid());
        QVERIFY(!UpdateCheck::parseRelease(release("nightly")).isValid());
    }

    void testServerIsTrusted()
    {
        qputenv("SHOTCUT_AI_UPDATE_URL", "http://127.0.0.1:8765/latest");
        QCOMPARE(UpdateCheck::releasesUrl(), QUrl("http://127.0.0.1:8765/latest"));
        QVERIFY(UpdateCheck::isTrustedUrl(QUrl("http://127.0.0.1:8765/Shotcut-AI-Setup.exe")));
        QVERIFY(!UpdateCheck::isTrustedUrl(QUrl("http://127.0.0.1:9999/x")));
        qunsetenv("SHOTCUT_AI_UPDATE_URL");
    }

    void installedOrPortable()
    {
        QTemporaryDir root;
        QDir(root.path()).mkdir("bin");
        const auto bin = QDir(root.path()).filePath("bin");
        QVERIFY(!UpdateCheck::isInstalledCopy(bin));
        QFile uninstaller(QDir(root.path()).filePath("unins000.exe"));
        QVERIFY(uninstaller.open(QIODevice::WriteOnly));
        uninstaller.close();
        QVERIFY(UpdateCheck::isInstalledCopy(bin));
        QVERIFY(UpdateCheck::installerArguments().contains("/UPDATE=1"));
        QVERIFY(UpdateCheck::installerArguments().contains("/SILENT"));
    }
};

QTEST_GUILESS_MAIN(TestUpdateCheck)
#include "test_update_check.moc"
