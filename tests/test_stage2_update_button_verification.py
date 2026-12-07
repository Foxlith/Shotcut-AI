#!/usr/bin/env python3
"""
test_stage2_update_button_verification.py

Stage 2 of docs/analisis-y-rutas-2026-12.md, asked by Fox: "when I update the app from the
repository, the apps already on the desktop show Update".

- R1: Every build of master publishes a GitHub release v<y>.<m>.<d>.<run> with the
      installer and the portable zip; the version has the run number, so two builds of a
      day are different versions
- C1: Installed copies ask the GitHub releases API (src/updatecheck.cpp, unit tested by
      tests/test_update_check.cpp) at most once a day, and only trust https addresses of
      GitHub; Help > Check for Updates and Settings > Check for Updates at Startup
- B1: An orange Update button appears next to Jobs; it gives way like the other buttons
      so that Export stays in the top bar
- U1: Updating downloads the installer, checks its size and SHA-256, keeps the project
      like a language change (keepSessionForRestart) and runs the installer silently with
      UPDATE=1; the installer opens Shotcut AI again, which says it was updated. A
      portable copy opens the release page instead
- T1: Spanish texts and the documentation
"""

import re
import unittest
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
SRC = PROJECT_ROOT / "src"
MAIN = SRC / "mainwindow.cpp"
WORKFLOW = PROJECT_ROOT / ".github" / "workflows" / "build-windows-shotcut-ai.yml"
ISS = PROJECT_ROOT / "packaging" / "windows" / "shotcut-ai.iss"
SPANISH = PROJECT_ROOT / "translations" / "shotcut_es.ts"


def read(path):
    return Path(path).read_text(encoding="utf-8")


def flat(text):
    return re.sub(r"\(\s+", "(", re.sub(r"\s+", " ", text))


def function(source, signature):
    begin = source.index("{", source.index(signature))
    depth = 0
    for index in range(begin, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[begin:index + 1]
    raise ValueError(signature)


class TestR1Releases(unittest.TestCase):
    def setUp(self):
        self.workflow = read(WORKFLOW)

    def test_version_has_the_run(self):
        self.assertRegex(self.workflow, r"VERSION=\$\(date \+%y\.%m\.%d[^\n]*\)\.\$\{\{ github\.run_number \}\}")

    def test_publishes_on_master_only(self):
        step = self.workflow[self.workflow.index("- name: Publish the release"):]
        self.assertIn("github.event_name == 'push' && github.ref == 'refs/heads/master'", step)
        self.assertIn('gh release create "v$env:VERSION" dist\\Shotcut-AI-Setup.exe '
                      'dist\\Shotcut-AI-windows-x64.zip', step)
        self.assertIn("--latest", step)
        self.assertIn("contents: write", self.workflow)


class TestC1Check(unittest.TestCase):
    def test_module(self):
        source = read(SRC / "updatecheck.cpp")
        self.assertIn("https://api.github.com/repos/Foxlith/Shotcut-AI/releases/latest", source)
        self.assertIn('url.scheme() != QLatin1String("https")', source)
        self.assertIn("QVersionNumber::compare(next, now) > 0", source)
        self.assertIn("updatecheck.cpp updatecheck.h", read(SRC / "CMakeLists.txt"))
        tests = read(PROJECT_ROOT / "tests" / "CMakeLists.txt")
        self.assertIn("add_test(NAME update_check COMMAND test_update_check)", tests)

    def test_once_a_day_and_menus(self):
        setup = flat(function(read(MAIN), "void MainWindow::setupUpdateCheck()"))
        self.assertIn("Settings.updateCheckEnabled()", setup)
        self.assertIn("last.secsTo(QDateTime::currentDateTime()) > 20 * 3600", setup)
        self.assertIn('tr("Check for Updates")', setup)
        self.assertIn('tr("Check for Updates at Startup")', setup)
        self.assertIn('settings.value("update/check", true)', read(SRC / "settings.cpp"))
        check = flat(function(read(MAIN), "void MainWindow::checkForUpdate(bool interactive)"))
        self.assertIn("QNetworkRequest::NoLessSafeRedirectPolicy", check)
        self.assertIn("UpdateCheck::isNewer(qApp->applicationVersion(), release.version)", check)


class TestB1Button(unittest.TestCase):
    def test_button_and_room(self):
        main = read(MAIN)
        setup = flat(function(main, "void MainWindow::setupUpdateCheck()"))
        self.assertIn("m_updateAction = ui->mainToolBar->insertWidget(ui->actionJobs, m_updateButton);",
                      setup)
        self.assertIn("m_updateAction->setVisible(false);", setup)
        adjust = flat(function(main, "void MainWindow::adjustMainToolbar()"))
        self.assertIn('"updateButton"', adjust)
        self.assertNotIn("actionEncode", adjust)


class TestU1Update(unittest.TestCase):
    def setUp(self):
        self.main = read(MAIN)

    def test_download_checks(self):
        body = flat(function(self.main, "void MainWindow::downloadAndInstallUpdate()"))
        self.assertIn("QCryptographicHash::Sha256", body)
        self.assertIn("hash->result().toHex() != m_latestRelease.sha256", body)
        self.assertIn("QFileInfo(target).size() != m_latestRelease.installerSize", body)
        keep = body.index('keepSessionForRestart(QStringLiteral("update"))')
        start = body.index("QProcess::startDetached(target, UpdateCheck::installerArguments())")
        self.assertLess(body.index("hash->result()"), keep)
        self.assertLess(keep, start)
        self.assertIn("cancelSessionForRestart();", body[start:])

    def test_portable_opens_the_page(self):
        body = flat(function(self.main, "void MainWindow::onUpdateTriggered()"))
        self.assertIn("UpdateCheck::isInstalledCopy(qApp->applicationDirPath())", body)
        self.assertIn("QDesktopServices::openUrl(m_latestRelease.page);", body)

    def test_installer_reopens_and_app_says_so(self):
        iss = read(ISS)
        self.assertIn('Filename: "{app}\\bin\\shotcut.exe"; Flags: nowait; Check: IsUpdate', iss)
        self.assertIn("ExpandConstant('{param:UPDATE|0}') = '1'", iss)
        # The normal launch after an interactive install stays.
        self.assertIn("Flags: postinstall nowait skipifsilent", iss)
        self.assertIn('"/UPDATE=1"', read(SRC / "updatecheck.cpp"))
        restore = function(self.main, "bool MainWindow::restoreAfterLanguageRestart")
        self.assertIn('reason == QLatin1String("update")', restore)
        self.assertIn('tr("Shotcut AI updated to version %1")', restore)


class TestR1WindowsVersion(unittest.TestCase):
    def test_resource_takes_four_numbers(self):
        # windres refused "26,12,6,28,0": the build number is the fourth number.
        rc = read(PROJECT_ROOT / "packaging" / "windows" / "shotcut.rc.in")
        self.assertIn("FILEVERSION ${PRODUCT_VERSION}\n", rc)
        self.assertNotIn("${PRODUCT_VERSION},0", rc)
        cmake = read(SRC / "CMakeLists.txt")
        self.assertIn('set(PRODUCT_VERSION "${PROJECT_VERSION_MAJOR},${PROJECT_VERSION_MINOR},'
                      '${PROJECT_VERSION_PATCH},${PRODUCT_VERSION_TWEAK}")', cmake)


class TestT1Texts(unittest.TestCase):
    def test_spanish(self):
        spanish = read(SPANISH)
        main = re.search(r"<context>\s*<name>MainWindow</name>(.*?)</context>", spanish, re.S).group(1)
        for source, translation in (("Update", "Actualizar"),
                                    ("Update Now", "Actualizar ahora"),
                                    ("Check for Updates", "Buscar actualizaciones"),
                                    ("Shotcut AI updated to version %1",
                                     "Shotcut AI se actualizó a la versión %1")):
            self.assertRegex(main, r"<source>%s</source>\s*<translation>%s</translation>"
                             % (re.escape(source), re.escape(translation)))

    def test_documented(self):
        guide = read(PROJECT_ROOT / "docs" / "guia-principiante.md")
        self.assertIn("Actualizar", guide)
        self.assertIn("[x] **2.1 Una release", read(PROJECT_ROOT / "docs" / "analisis-y-rutas-2026-12.md"))


if __name__ == "__main__":
    unittest.main(verbosity=2)
