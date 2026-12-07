#!/usr/bin/env python3
"""
test_stage0_quick_fixes_verification.py

Stage 0 of docs/analisis-y-rutas-2026-12.md: quick fixes found by the December analysis.

- E1: Export never leaves the top bar. When the bar is full, the project metadata line goes
      first, then the text of Undo, Redo, Jobs and the AI chip and the padding of the
      workspace switcher, and last the AI chip; Export itself is never hidden
- T1: The Playlist panel is "Medios" in Spanish, short enough for its tab
- L1: The Language menu shows every language in its own language, with the English name
      in the tooltip, and the notice after a language restart uses the same names
- S1: The Linux CI runs the application under Xvfb and edits through MCP
"""

import re
import unittest
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
MAIN = PROJECT_ROOT / "src" / "mainwindow.cpp"
QSS = PROJECT_ROOT / "capcut_theme.qss"
SPANISH = PROJECT_ROOT / "translations" / "shotcut_es.ts"
LINUX_CI = PROJECT_ROOT / ".github" / "workflows" / "check-linux-build.yml"


def read(path):
    return Path(path).read_text(encoding="utf-8")


def flat(text):
    return re.sub(r"\(\s+", "(", re.sub(r"\s+", " ", text))


def block(source, start):
    begin = source.index("{", source.index(start))
    depth = 0
    for index in range(begin, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[begin:index + 1]
    raise ValueError(start)


class TestE1ExportStays(unittest.TestCase):
    def setUp(self):
        self.main = read(MAIN)
        self.adjust = flat(block(self.main, "void MainWindow::adjustMainToolbar()"))

    def test_steps_in_order(self):
        steps = [
            "if (needed() > available) setMetaVisible(false);",
            "if (needed() > available) setCompact(true);",
            "if (needed() > available && m_aiStatusAction) m_aiStatusAction->setVisible(false);",
        ]
        positions = [self.adjust.index(step) for step in steps]
        self.assertEqual(positions, sorted(positions))
        # Each call starts from the full bar, so it grows back on wider windows.
        start = self.adjust.index("setMetaVisible(true); setCompact(false);")
        self.assertLess(start, positions[0])

    def test_export_is_never_hidden(self):
        self.assertNotIn("actionEncode", self.adjust)
        self.assertNotIn("exportButton", self.adjust)

    def test_compact_buttons_and_switcher(self):
        for name in ("undoButton", "redoButton", "jobsButton"):
            self.assertIn('"%s"' % name, self.adjust)
        self.assertIn("Qt::ToolButtonIconOnly", self.adjust)
        self.assertIn('switcher->setProperty("compact", compact);', self.adjust)
        rule = 'QWidget#workspaceSwitcher[compact="true"] QToolButton'
        self.assertIn(rule, read(QSS))
        # The built-in copy of the theme has the same rule.
        self.assertIn(rule.replace('"', '\\"'), self.main)

    def test_project_info_still_updates_the_bar(self):
        self.assertIn("adjustMainToolbar();",
                      flat(block(self.main, "void MainWindow::updateProjectInfo()")))


class TestT1MediaTab(unittest.TestCase):
    def test_playlist_dock_title_is_short_in_spanish(self):
        spanish = read(SPANISH)
        context = re.search(r"<name>PlaylistDock</name>(.*?)</context>", spanish, re.S).group(1)
        self.assertRegex(context, r"<source>Playlist</source>\s*<translation>Medios</translation>")
        # The menus keep the long name.
        main_context = re.search(r"<name>MainWindow</name>(.*?)</context>", spanish, re.S).group(1)
        self.assertRegex(main_context,
                         r"<source>Playlist</source>\s*<translation>Lista de reproducción</translation>")


class TestL1LanguageNames(unittest.TestCase):
    def setUp(self):
        self.main = read(MAIN)

    def test_every_language_has_its_own_name(self):
        codes = set(re.findall(r'a->setData\("([^"]+)"\);', self.main))
        table = self.main[self.main.index("nativeNames{"):]
        table = table[:table.index("};")]
        names = dict(re.findall(r'\{"([A-Za-z_-]+)",\s*(?:QString::fromUtf8\()?"([^"]+)"', table))
        self.assertEqual(codes, set(names))
        self.assertEqual(names["es"], "Español")
        self.assertEqual(names["de"], "Deutsch")
        self.assertEqual(names["pt_BR"], "Português (Brasil)")

    def test_tooltip_and_notice(self):
        self.assertIn("action->setToolTip(action->text());", self.main)
        self.assertIn("ui->menuLanguage->setToolTipsVisible(true);", self.main)
        restore = block(self.main, "bool MainWindow::restoreAfterLanguageRestart")
        self.assertIn("m_languagesGroup->actions()", restore)
        self.assertNotIn("nativeLanguageName", restore)


class TestS1LinuxLiveCheck(unittest.TestCase):
    def test_runs_the_app_and_edits(self):
        ci = read(LINUX_CI)
        self.assertIn("xvfb-run", ci)
        self.assertIn("SDL_AUDIODRIVER=dummy", ci)
        self.assertIn("tests/live_mcp_smoke.py --media", ci)
        self.assertIn("--bridge install/share/shotcut/mcp/shotcut_mcp_bridge.py", ci)
        self.assertLess(ci.index("Unit tests"), ci.index("Live check of the running app"))


if __name__ == "__main__":
    unittest.main(verbosity=2)
