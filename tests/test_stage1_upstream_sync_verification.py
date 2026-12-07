#!/usr/bin/env python3
"""
test_stage1_upstream_sync_verification.py

Stage 1 of docs/analisis-y-rutas-2026-12.md: Shotcut AI up to date with upstream Shotcut
(mltframework/shotcut, 05/12/2026), keeping every Grafito and AI change.

- U1: Upstream's AI pieces are in: the Coproducer chat panel, its MCP server and its
      providers; the panel sits as a tab next to our AI Assistant
- U2: Our AI agent server keeps its fixed port and its tools; the two MCP servers are
      documented side by side
- U3: Upstream changes that met Grafito were merged by hand: clickable volume labels,
      the clip layout of Track.qml (with our empty-track hint), rounded corners as a
      setting, and Lucide icons instead of Oxygen in the new QML
- U4: Every new upstream string, and the Grafito strings that were never translated,
      has a Spanish translation; no Spanish text is written in a form
- U5: Whisper models keep upstream's SHA-256 check, also in the analysis server, and the
      Windows build ships llama-server for the local model of the chat
- U6: A monthly workflow merges upstream again: a pull request when clean, an issue
      with the files when there are conflicts
"""

import re
import unittest
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
SRC = PROJECT_ROOT / "src"
MAIN = SRC / "mainwindow.cpp"
SPANISH = PROJECT_ROOT / "translations" / "shotcut_es.ts"
WORKFLOW = PROJECT_ROOT / ".github" / "workflows" / "build-windows-shotcut-ai.yml"
BUNDLE = PROJECT_ROOT / "scripts" / "bundle-windows-msys2.sh"


def read(path):
    return Path(path).read_text(encoding="utf-8")


def flat(text):
    return re.sub(r"\(\s+", "(", re.sub(r"\s+", " ", text))


def spanish_context(name):
    match = re.search(r"<context>\s*<name>%s</name>(.*?)</context>" % re.escape(name),
                      read(SPANISH), re.S)
    return match.group(1) if match else ""


class TestU1UpstreamAi(unittest.TestCase):
    def test_upstream_files_present(self):
        for path in ("mcp/mcpserver.cpp", "mcp/shotcuttools.cpp", "mcp/projectinspector.cpp",
                     "docks/coproducerdock.cpp", "dialogs/coproducersettingsdialog.cpp",
                     "coproducer/openaicompatibleprovider.cpp",
                     "coproducer/localllamaserverprovider.cpp",
                     "qml/views/coproducer/coproducer.qml"):
            self.assertTrue((SRC / path).is_file(), path)

    def test_coproducer_tab_next_to_ai_assistant(self):
        main = flat(read(MAIN))
        self.assertIn("m_coproducerDock = new CoproducerDock(m_mcpServer->boundPort(), this);", main)
        self.assertIn("tabifyDockWidget(m_aiAssistantDock, m_coproducerDock);", main)
        self.assertIn("m_aiAssistantDock = new AiAssistantDock(m_undoStack, this);", main)
        # Both includes survived the merge.
        self.assertIn('#include "docks/aiassistantdock.h"', main)
        self.assertIn('#include "docks/coproducerdock.h"', main)


class TestU2TwoServers(unittest.TestCase):
    def test_our_server_unchanged(self):
        server = read(SRC / "aiagentserver.cpp")
        self.assertIn('settings.value("aiServer/port", 9999)', read(SRC / "settings.cpp"))
        self.assertIn("QHostAddress::LocalHost", server)

    def test_documented(self):
        doc = read(PROJECT_ROOT / "docs" / "ai-mcp.md")
        self.assertIn("## Dos servidores MCP", doc)
        for tool in ("shotcut_project_inspect", "shotcut_timeline_summary",
                     "shotcut_forum_search", "shotcut_documentation_search"):
            self.assertIn(tool, doc)


class TestU3HandMerged(unittest.TestCase):
    def test_volume_labels(self):
        player = flat(read(SRC / "player.cpp"))
        self.assertIn("m_volumeSlider->setRange(0, 990);", player)
        self.assertIn("connect(dbScale, &AudioScale::volumeSelected, this, setVolumeFromScale);",
                      player)
        self.assertNotIn("m_volumeSlider->setRange(0, 99);", player)

    def test_track_layout_and_hint(self):
        track = flat(read(SRC / "qml" / "views" / "timeline" / "Track.qml"))
        self.assertIn("function scheduleClipLayout()", track)
        self.assertIn("function applyClipLayout()", track)
        self.assertIn("readonly property bool isEmpty:", track)
        # applyClipLayout() bumps layoutEpoch, which isEmpty reads.
        apply = track[track.index("function applyClipLayout()"):]
        self.assertIn("layoutEpoch++;", apply[:apply.index("color: 'transparent'")])
        self.assertNotIn("relayoutClips", track)

    def test_rounded_corners_setting(self):
        clip = read(SRC / "qml" / "views" / "timeline" / "Clip.qml")
        self.assertIn("settings.timelineRoundedCorners ? 6 : 0", clip)
        self.assertIn("border.color: clipRoot.frameColor", clip)
        self.assertNotIn("<<<<<<<", clip)

    def test_no_oxygen_in_new_qml(self):
        for path in ("qml/views/coproducer/coproducer.qml", "qml/views/keyframes/ParameterHead.qml"):
            self.assertNotIn("icons/oxygen", read(SRC / path), path)

    def test_no_conflict_markers(self):
        for path in list(SRC.rglob("*.cpp")) + list(SRC.rglob("*.h")) + list(SRC.rglob("*.qml")):
            text = read(path)
            self.assertNotRegex(text, r"(?m)^(<<<<<<<|>>>>>>>) ", str(path))


class TestU4Spanish(unittest.TestCase):
    def test_upstream_ai_strings(self):
        cases = {
            "coproducer": ("AI Chat", "Chat con IA"),
            "CoproducerDock": ("Thinking...", "Pensando..."),
            "CoproducerSettingsDialog": ("Local model", "Modelo local"),
            "Coproducer::LocalLlamaServerProvider": ("Loading model %1...", "Cargando el modelo %1..."),
            "Coproducer::OpenAiCompatibleProvider": ("Model: %1", "Modelo: %1"),
            "MainWindow": ("Copy MCP Endpoint", "Copiar el punto de acceso MCP"),
        }
        for context, (source, translation) in cases.items():
            self.assertRegex(spanish_context(context),
                             r"<source>%s</source>\s*<translation>%s</translation>"
                             % (re.escape(source), re.escape(translation)), context)

    def test_grafito_strings(self):
        main = spanish_context("MainWindow")
        for source, translation in (("Grafito Modern", "Grafito Moderno"),
                                    ("Show Menu Bar", "Mostrar la barra de menús")):
            self.assertRegex(main, r"<source>%s</source>\s*<translation>%s</translation>"
                             % (source, translation))
        timeline = spanish_context("timeline")
        self.assertIn("<translation>Arrastra vídeo aquí</translation>", timeline)

    def test_no_spanish_in_forms(self):
        for form in SRC.rglob("*.ui"):
            text = read(form)
            for word in ("Haga clic", "Importar Archivos", "Arrastra"):
                self.assertNotIn(word, text, form)


class TestU5ModelsAndLlama(unittest.TestCase):
    def test_whisper_sha256(self):
        analysis = read(PROJECT_ROOT / "scripts" / "shotcut_analysis.py")
        self.assertIn('sha256:\\s*"([0-9a-fA-F]{64})"', analysis)
        models = read(SRC / "qml" / "extensions" / "whispermodel.qml")
        self.assertEqual(models.count("file:"), models.count("sha256:"))

    def test_llama_server_bundled(self):
        workflow = read(WORKFLOW)
        self.assertIn("mingw-w64-ucrt-x86_64-llama.cpp", workflow)
        self.assertIn("-DSHOTCUT_ENABLE_LLAMA_SERVER=ON", workflow)
        self.assertIn("llama-server.exe", workflow)
        self.assertIn('cp -v "$PREFIX/bin/llama-server.exe" "$DIST/bin/"', read(BUNDLE))



class TestU6MonthlySync(unittest.TestCase):
    def test_workflow(self):
        sync = read(PROJECT_ROOT / ".github" / "workflows" / "sync-upstream.yml")
        self.assertIn("cron: '17 6 3 * *'", sync)
        self.assertIn("https://github.com/mltframework/shotcut master", sync)
        self.assertIn("gh pr create --base master", sync)
        self.assertIn("gh issue create", sync)
        self.assertIn("git merge --abort", sync)
        # Never straight to master.
        self.assertNotIn("git push origin master", sync)


if __name__ == "__main__":
    unittest.main(verbosity=2)
