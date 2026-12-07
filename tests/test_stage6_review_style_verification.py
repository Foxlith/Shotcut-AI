#!/usr/bin/env python3
"""
test_stage6_review_style_verification.py

Stage 6 of docs/analisis-y-rutas-2026-12.md: review, styles and quality.

- R1: the review loop: render_preview (a contact sheet of the edit), review_timeline (black,
      flash cuts, texts, audio, ending, and a checklist) and get_frame that waits for the
      frame of a seek
- S1: text styles shared by add_title, EditPlan texts and add_subtitles; subtitles burned in
      with Shotcut's Subtitle Burn In filter on the output, written to the feed at once
- V1: reframe_vertical makes a 9:16 copy next to the saved project and never changes it
- K1: the Skill editor-video, a brief, six styles and a Claude Code plugin
- E1: fifteen eval tasks, a rubric and a runner where Claude does them by itself
"""

import glob
import json
import re
import unittest
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
SRC = PROJECT_ROOT / "src"
TOOLS = SRC / "ai" / "aitools.cpp"
PLUGIN = PROJECT_ROOT / "ai" / "plugin"


def read(path):
    return Path(path).read_text(encoding="utf-8")


def flat(text):
    return re.sub(r"\s+", " ", text)


def tool(source, name):
    start = source.index('add("%s",' % name)
    following = source.find('\n    add("', start + 1)
    return flat(source[start:following if following > 0 else len(source)])


class TestR1Review(unittest.TestCase):
    def setUp(self):
        self.source = read(TOOLS)

    def test_render_preview(self):
        body = tool(self.source, "render_preview")
        self.assertIn("readOnly(),", body)
        self.assertIn("MLT.image(copy, position, width, height)", body)
        self.assertIn("QPainter painter(&sheet);", body)
        self.assertIn('{"mimeType", "image/jpeg"}', body)
        self.assertIn("timeline()->subtitlesModel()->commitPendingChanges();", body)

    def test_review_timeline(self):
        body = tool(self.source, "review_timeline")
        for kind in ('"black"', '"flash_cut"', '"text_too_short"', '"texts_together"',
                     '"sound_after_picture"', '"music_ends_early"', '"muted_track"',
                     '"hidden_track"', '"too_loud"', '"hard_ending"'):
            self.assertIn(kind, body)
        self.assertIn('"checklist", checklist', body)
        self.assertIn("qMax(1.5, 0.5 + words / 3.0)", body)

    def test_get_frame_after_seek(self):
        body = tool(self.source, "get_frame")
        self.assertIn("position = MLT.producer()->position();", body)
        self.assertIn("videoWidget->imagePosition()", body)
        self.assertIn("int imagePosition() const;", read(SRC / "videowidget.h"))


class TestS1Styles(unittest.TestCase):
    def setUp(self):
        self.source = read(TOOLS)

    def test_shared_styles(self):
        for style in ('{"classic",', '{"bold",', '{"boxed",', '{"minimal",'):
            self.assertIn(style, self.source)
        self.assertIn('{"shotcut:aiStyle", QString::fromLatin1(style->id)}', flat(self.source))
        self.assertIn("const QString &style,", self.source)  # placeTitle
        self.assertIn('"style": {"type": "string", "enum": ["classic", "bold", "boxed", "minimal"]',
                      flat(read(SRC / "ai" / "editplan.cpp")))
        self.assertIn('textItem["style"] = style;', self.source)

    def test_subtitles(self):
        body = tool(self.source, "add_subtitles")
        self.assertIn("model->importSubtitlesToNewTrack(track, subtitleItems);", body)
        self.assertIn("model->commitPendingChanges();", body)
        self.assertIn('addOutputFilter(QStringLiteral("subtitles"), parameters, error)', body)
        self.assertIn('parameters.insert("feed", name);', body)
        self.assertIn('return edit(tr("Add subtitles")', body)
        self.assertIn("void commitPendingChanges();", read(SRC / "models" / "subtitlesmodel.h"))


class TestV1Vertical(unittest.TestCase):
    def test_copy_not_the_original(self):
        body = tool(read(TOOLS), "reframe_vertical")
        self.assertIn("MAIN.isWindowModified()", body)
        self.assertIn("Save the project first", body)
        self.assertIn("current.dir().absoluteFilePath(name)", body)
        self.assertIn("Give another name: the current project stays as it is.", body)
        self.assertIn('property("transition.rect", rect)', body)
        self.assertIn('properties.value("meta.media.width")', body)
        self.assertIn("MAIN.open(target);", body)


class TestK1Skill(unittest.TestCase):
    def test_skill_and_plugin(self):
        skill = read(PLUGIN / "skills" / "editor-video" / "SKILL.md")
        self.assertTrue(skill.startswith("---\nname: editor-video\ndescription: "))
        for words in ("review_timeline", "render_preview", "dry_run", "Reglas de oficio",
                      "nunca a mitad de palabra", "−14 LUFS", "Nunca"):
            self.assertIn(words, skill)
        styles = sorted(Path(p).stem for p in glob.glob(str(PLUGIN / "skills" / "editor-video" / "estilos" / "*.json")))
        self.assertEqual(styles, ["corporativo", "entrevista", "reel_dinamico", "trailer",
                                  "tutorial", "vlog"])
        for name in styles:
            style = json.loads(read(PLUGIN / "skills" / "editor-video" / "estilos" / (name + ".json")))
            self.assertIn(style["textos"]["style"], ("classic", "bold", "boxed", "minimal"))
            self.assertIn(style["formato"], ("16:9", "9:16"))
        plugin = json.loads(read(PLUGIN / ".claude-plugin" / "plugin.json"))
        self.assertEqual(plugin["name"], "shotcut-ai")
        mcp = json.loads(read(PLUGIN / ".mcp.json"))
        self.assertEqual(mcp["mcpServers"]["shotcut-ai"]["url"], "http://127.0.0.1:9999/mcp")
        market = json.loads(read(PROJECT_ROOT / ".claude-plugin" / "marketplace.json"))
        self.assertEqual(market["plugins"][0]["source"], "./ai/plugin")


class TestE1Evals(unittest.TestCase):
    def test_fifteen_tasks_and_rubric(self):
        tasks = sorted(glob.glob(str(PROJECT_ROOT / "ai" / "evals" / "*.json")))
        self.assertGreaterEqual(len(tasks), 15)
        rubric = read(PROJECT_ROOT / "ai" / "evals" / "RUBRICA.md")
        for words in ("Duración", "Cortes limpios", "Audio correcto", "Estética del estilo", "--grade"):
            self.assertIn(words, rubric)
        runner = read(PROJECT_ROOT / "scripts" / "run_ai_evals.py")
        self.assertIn("client.messages.stream(", runner.replace("anthropic_client", "client"))
        self.assertIn('"eager_input_streaming": True', runner)
        self.assertIn('response.stop_reason in ("refusal", "max_tokens")', runner)
        self.assertIn('"--without-plan"', runner)
        self.assertIn('default="claude-opus-5-5"', runner)
        self.assertIn("--save-dir", read(PROJECT_ROOT / "scripts" / "run_edit_plan_evals.py"))

    def test_documented(self):
        analysis = read(PROJECT_ROOT / "docs" / "analisis-y-rutas-2026-12.md")
        self.assertIn("- [x] Bucle de revisión", analysis)
        self.assertIn("- [x] Conjunto completo de *evals* con rúbrica", analysis)
        docs = read(PROJECT_ROOT / "docs" / "ai-mcp.md")
        self.assertIn("## Skill `editor-video` y plugin de Claude Code", docs)
        self.assertIn("| `review_timeline` |", docs)
        self.assertIn("<translation>Añadir subtítulos</translation>",
                      read(PROJECT_ROOT / "translations" / "shotcut_es.ts"))


if __name__ == "__main__":
    unittest.main(verbosity=2)
