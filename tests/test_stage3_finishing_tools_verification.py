#!/usr/bin/env python3
"""
test_stage3_finishing_tools_verification.py

Stage 3 of docs/analisis-y-rutas-2026-12.md (Delivery 2 of the roadmap): the AI can finish
a video, not only cut it.

- X1: export_video renders the timeline like the Export panel (an EncodeJob with an
      avformat consumer) with the profiles youtube_1080p, youtube_4k and draft; the size
      follows the shape of the project; it never overwrites without overwrite, never
      writes over a file of the project, and get_jobs follows the job (done or failed,
      with the end of the log)
- T1: add_transition makes the crossfade of the timeline (AddTransitionCommand, ripple)
      between a clip and the one just before it
- H1: add_title puts a Text: Simple filter on a transparent clip of a "Titles" track
- A1: set_volume (Gain / Volume) and normalize_audio (Normalize: One Pass, -14 LUFS)
      reuse one filter per clip
- M1: add_marker and list_markers use the markers of the timeline (undoable)
- D1: the instructions, the YouTube recipe, the docs and Spanish
"""

import re
import unittest
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
TOOLS = PROJECT_ROOT / "src" / "ai" / "aitools.cpp"
SPANISH = PROJECT_ROOT / "translations" / "shotcut_es.ts"


def read(path):
    return Path(path).read_text(encoding="utf-8")


def flat(text):
    return re.sub(r"\(\s+", "(", re.sub(r"\s+", " ", text))


def tool(source, name):
    start = source.index('add("%s",' % name)
    following = source.find('\n    add("', start + 1)
    return flat(source[start:following if following > 0 else len(source)])


def helper(source, signature):
    """A function of the anonymous namespace (Stage 4 shares them with apply_edit_plan)."""
    start = source.index(signature)
    return flat(source[start:source.index("\n}\n", start)])


class Base(unittest.TestCase):
    def setUp(self):
        self.source = read(TOOLS)


class TestX1Export(Base):
    def test_profiles(self):
        for profile in ("youtube_1080p", "youtube_4k", "draft"):
            self.assertIn('{"%s",' % profile, self.source)
        size = flat(self.source[self.source.index("QSize exportSize("):])
        self.assertIn("if (width >= height)", size[:600])

    def test_like_the_export_panel(self):
        self.assertIn("return startExport(*profile, target);", tool(self.source, "export_video"))
        body = helper(self.source, "Mcp::ToolResult startExport(")
        self.assertIn("MLT.saveXML(xmlPath, MAIN.multitrack(), false, &tmp, false);", body)
        self.assertIn('consumer.setAttribute("mlt_service", "avformat");', body)
        self.assertIn('consumer.setAttribute("vcodec", "libx264");', body)
        self.assertIn('consumer.setAttribute("acodec", "aac");', body)
        self.assertIn('setAttribute("autoclose", 1);', body)
        self.assertIn("auto job = new EncodeJob(", body)
        self.assertIn("followJob(job);", body)
        self.assertIn("JOBS.add(job);", body)

    def test_safety(self):
        self.assertIn("checkExportTarget(*profile,", tool(self.source, "export_video"))
        check = helper(self.source, "bool checkExportTarget(")
        self.assertIn("QFileInfo::exists(target) && !overwrite", check)
        self.assertIn("JOBS.targetIsInProgress(target)", check)
        self.assertIn("dom.toString(0).contains(QDir::fromNativeSeparators(target))",
                      helper(self.source, "Mcp::ToolResult startExport("))

    def test_jobs(self):
        status = flat(self.source[self.source.index("QString jobStatus(AbstractJob *job)"):])[:900]
        self.assertIn("jobResults().contains(job)", status)
        self.assertIn('QStringLiteral("running")', status)
        json = flat(self.source[self.source.index("QJsonObject jobJson("):])[:900]
        self.assertIn('json.insert("log_end", job->log().right(800));', json)
        self.assertIn("readOnly(),", tool(self.source, "get_jobs"))


class TestT1Transition(Base):
    def test_timeline_command(self):
        body = tool(self.source, "add_transition")
        self.assertIn("multitrack()->addTransitionValid(track, track, clip, position, true)", body)
        self.assertIn("new Timeline::AddTransitionCommand(*timeline(), track, clip, position, true)",
                      body)
        self.assertIn("MAIN.undoStack()->push(command);", body)
        self.assertIn("isBlank(track, clip - 1)", body)
        self.assertIn('return edit(tr("Add transition")', body)


class TestH1Title(Base):
    def test_text_filter_on_a_titles_track(self):
        body = tool(self.source, "add_title")
        self.assertIn("const int clip = placeTitle(track,", body)
        self.assertIn("titlesTrack(created)", body)
        place = helper(self.source, "int placeTitle(")
        self.assertIn('Mlt::Producer clipProducer(MLT.profile(), "color:#00000000");', place)
        self.assertIn('addClipFilter(track, clip, QStringLiteral("dynamicText"), parameters, error)',
                      place)
        for position in ("top", "center", "bottom"):
            self.assertIn('{"%s", "' % position, self.source)
        titles = flat(self.source[self.source.index("int titlesTrack(bool &created)"):])[:900]
        self.assertIn('AiTools::tr("Titles")', titles)
        self.assertIn("timeline()->addVideoTrack()", titles)


class TestA1Audio(Base):
    def test_one_filter_per_clip(self):
        volume = tool(self.source, "set_volume")
        self.assertIn('clipFilterRow(track, clip, QStringLiteral("audioGain"))', volume)
        self.assertIn('{"level", gain}', volume)
        normalize = tool(self.source, "normalize_audio")
        self.assertIn('clipFilterRow(track, clip, QStringLiteral("dynamic_loudness"))', normalize)
        self.assertIn('arguments.value("target_lufs").toDouble(-14.0)', normalize)


class TestM1Markers(Base):
    def test_markers(self):
        body = tool(self.source, "add_marker")
        self.assertIn("markers->append(marker);", body)
        self.assertIn("Settings.markerColor()", body)
        self.assertIn("readOnly(),", tool(self.source, "list_markers"))


class TestD1Texts(Base):
    def test_instructions_and_recipe(self):
        # C++ splits long strings: join the pieces before looking.
        joined = re.sub(r'"\s*"', "", self.source)
        self.assertIn("export_video renders it", joined)
        self.assertIn("Then export it with export_video (youtube_1080p)", joined)

    def test_docs_and_spanish(self):
        docs = read(PROJECT_ROOT / "docs" / "ai-mcp.md")
        for name in ("export_video", "get_jobs", "add_transition", "add_title", "set_volume",
                     "normalize_audio", "add_marker", "list_markers"):
            self.assertIn("| `%s` |" % name, docs)
        self.assertNotIn("Exportar vídeo desde la IA llegará", docs)
        spanish = read(SPANISH)
        context = re.search(r"<context>\s*<name>AiTools</name>(.*?)</context>", spanish, re.S).group(1)
        for source, translation in (("Add transition", "Añadir transición"),
                                    ("Add title", "Añadir título"),
                                    ("Titles", "Títulos")):
            self.assertRegex(context, r"<source>%s</source>\s*<translation>%s</translation>"
                             % (source, translation))
        self.assertNotIn("Then tell me how to export it", spanish)


if __name__ == "__main__":
    unittest.main(verbosity=2)
