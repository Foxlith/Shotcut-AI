#!/usr/bin/env python3
"""
test_stage8_follow_match_verification.py

Stage 8 of docs/analisis-y-rutas-2026-12.md: the rest of item 3.7 (a 9:16 frame that follows
the subject) and item 5.4 (match the scenes of a script to the material) of
docs/ROADMAP_SHOTCUT_AI.md.

- F1: Framing (src/ai/framing.*) finds the subject without a vision model (motion, skin,
      detail), keeps the camera calm (dead zone, pan limit) and jumps only at a cut; it is
      unit tested (tests/test_framing.cpp)
- F2: reframe_vertical with follow keys the Size, Position & Rotate rectangle per clip, with
      the frame of each cut found by bisection
- F3: the rectangle covers the frame with fill (without fill an export kept the picture at
      its own size, which the preview did not show)
- K1: ken_burns (a slow zoom or pan) and picture_in_picture (a small picture in a corner) set
      the clip's Size, Position & Rotate filter in percent, as Shotcut writes it
- G1: shotcut-generate (roadmap 5.5), a separate MCP server: voice-overs with the voices of
      the computer and royalty-free background music, installed and configured next to
      shotcut-analysis, checked on Windows with its own voices
- O1: run_ai_evals.py --provider openai runs the tasks with any API compatible with OpenAI
      (roadmap 6.4: the system must not depend on one model)
- M1: match_script in shotcut-analysis: takes per scene from transcripts, names and the
      descriptions given, each best take used once, with the reason
"""

import json
import os
import re
import sys
import tempfile
import unittest
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
SRC = PROJECT_ROOT / "src"
TOOLS = SRC / "ai" / "aitools.cpp"
ANALYSIS = PROJECT_ROOT / "scripts" / "shotcut_analysis.py"


def read(path):
    return Path(path).read_text(encoding="utf-8")


def flat(text):
    return re.sub(r"\s+", " ", text)


def tool(source, name):
    start = source.index('add("%s",' % name)
    following = source.find('\n    add("', start + 1)
    return flat(source[start:following if following > 0 else len(source)])


def function(source, signature):
    start = source.index(signature)
    end = source.index("\n}\n", start)
    return flat(source[start:end])


class TestF1Framing(unittest.TestCase):
    def test_signs_of_a_subject_and_a_calm_camera(self):
        source = read(SRC / "ai" / "framing.cpp")
        for constant in ("kMotionWeight = 3.0", "kSkinWeight = 2.0", "kDetailWeight = 1.0",
                         "kDeadZone = 0.06", "kMaxPanPerSecond = 0.22", "kCutThreshold = 38.0"):
            self.assertIn(constant, source)
        follow = function(source, "Path follow(")
        self.assertIn("std::sort(values, values + 3);", follow)
        self.assertIn("if (i == 0 || path.cuts.at(i))", follow)
        self.assertIn("qBound(-maxStep, distance, maxStep)", follow)
        # Only Qt Gui: tested without the application.
        self.assertNotIn("mltcontroller", source)
        cmake = read(PROJECT_ROOT / "tests" / "CMakeLists.txt")
        self.assertIn("add_test(NAME framing COMMAND test_framing)", cmake)
        self.assertIn("ai/framing.cpp ai/framing.h", read(SRC / "CMakeLists.txt"))
        test = read(PROJECT_ROOT / "tests" / "test_framing.cpp")
        for case in ("interestIsWhereThePersonIs", "bestCenter", "followsAWalkCalmly",
                     "stillShotStaysStill", "jumpsAtACut"):
            self.assertIn("void %s()" % case, test)


class TestF2Follow(unittest.TestCase):
    def setUp(self):
        self.source = read(TOOLS)

    def test_follow_subject(self):
        body = function(self.source, "QString followSubject(")
        self.assertIn("MLT.image(producer, position, kWidth, kHeight)", body)
        self.assertIn("Framing::follow(frames, window, step / fps)", body)
        self.assertIn("Framing::isCut(image, last)", body)
        self.assertIn('QStringLiteral("|=")', body)
        self.assertNotIn("DEBUG", body)

    def test_reframe_vertical_follow(self):
        body = tool(self.source, "reframe_vertical")
        self.assertIn('"follow": {"type": "boolean"', body)
        self.assertIn('arguments.value("follow").toBool()', body)
        self.assertIn("timeline.time_to_frames(entry.attribute(\"in\")", body)
        self.assertIn('filter.setAttribute("in", filterIn);', body)
        self.assertIn('result["clips_following_the_subject"] = followed;', body)
        self.assertIn("follow: true keeps each subject in the", self.source)


class TestF3Cover(unittest.TestCase):
    def test_rectangle_covers_with_fill(self):
        body = tool(read(TOOLS), "reframe_vertical")
        self.assertIn('property("transition.fill", "1")', body)
        self.assertIn('property("transition.distort", "0")', body)
        self.assertIn("qMax(double(newWidth), newHeight * aspect)", body)
        self.assertIn("qBound(newWidth - pictureWidth, newWidth / 2.0 - center * pictureWidth, 0.0)",
                      body)


class TestK1KenBurnsAndPictureInPicture(unittest.TestCase):
    def setUp(self):
        self.source = read(TOOLS)

    def test_frame_helper(self):
        body = function(self.source, "int setClipFrame(")
        self.assertIn('{"transition.fill", 1}', body)
        self.assertIn('clipFilterRow(track, clip, QStringLiteral("affineSizePosition"))', body)
        self.assertIn('QStringLiteral("%1%/%2%:%3%x%4%")',
                      function(self.source, "QString percentRect("))

    def test_tools(self):
        ken = tool(self.source, "ken_burns")
        self.assertIn('edit(tr("Ken Burns"),', ken)
        self.assertIn('QStringLiteral("0=%1;-1=%2").arg(from, to)', ken)
        self.assertIn("qBound(100.0 - size, 50.0 - x * size, 0.0)", ken)
        pip = tool(self.source, "picture_in_picture")
        self.assertIn('edit(tr("Picture in picture"),', pip)
        self.assertIn("Nothing is under this clip", pip)
        spanish = read(PROJECT_ROOT / "translations" / "shotcut_es.ts")
        self.assertIn("<source>Ken Burns</source>\n        <translation>Efecto Ken Burns</translation>",
                      spanish)
        self.assertIn("<source>Picture in picture</source>\n        "
                      "<translation>Imagen dentro de imagen</translation>", spanish)
        self.assertIn("- [x] **3.7**", read(PROJECT_ROOT / "docs" / "ROADMAP_SHOTCUT_AI.md"))


class TestG1Generators(unittest.TestCase):
    def test_server(self):
        source = read(PROJECT_ROOT / "scripts" / "shotcut_generate.py")
        for name in ("check_setup", "list_voices", "voice_over", "background_music"):
            self.assertIn('tool("%s",' % name, source)
        # The text and the voice reach PowerShell in environment variables, not in the script.
        self.assertIn("[IO.File]::ReadAllText($env:SC_TEXT", source)
        self.assertNotIn(".format(text", source)
        self.assertIn("def free_name(folder, name, suffix):", source)
        imports = re.findall(r"^(?:import|from) (\w+)", source, re.M)
        self.assertEqual(sorted(set(imports)), sorted({"array", "json", "math", "os", "shutil",
                                                       "subprocess", "sys", "tempfile",
                                                       "threading", "wave", "pathlib"}))

    def test_music_and_never_overwriting(self):
        sys.path.insert(0, str(PROJECT_ROOT / "scripts"))
        import shotcut_generate as generate
        import wave
        with tempfile.TemporaryDirectory(prefix="stage8-music-") as folder:
            first = generate.background_music("calm", 4, folder, None)
            second = generate.background_music("calm", 4, folder, None)
            self.assertNotEqual(first["file"], second["file"])
            with wave.open(first["file"], "rb") as audio:
                self.assertEqual(audio.getnframes(), 4 * generate.RATE)
                frames = audio.readframes(audio.getnframes())
            # A fade in: the first sample is silent.
            self.assertEqual(frames[:2], b"\x00\x00")
            message, error = generate.call_tool("background_music",
                                                {"mood": "calm", "seconds": 4,
                                                 "folder": "relative"})
            self.assertTrue(error)
            self.assertIn("absolute", message)

    def test_installed_configured_and_checked(self):
        cmake = read(SRC / "CMakeLists.txt")
        self.assertEqual(cmake.count("${CMAKE_SOURCE_DIR}/scripts/shotcut_generate.py"), 3)
        protocol = read(SRC / "ai" / "mcpprotocol.cpp")
        self.assertIn('QStringLiteral("shotcut_generate.py")', protocol)
        self.assertEqual(protocol.count("generatorsPath(analysisPath)"), 6)
        self.assertIn("Mcp::generatorsPath(analysis)", read(SRC / "docks" / "aiassistantdock.cpp"))
        self.assertIn('QCOMPARE(Mcp::generatorsPath(analysis), generators);',
                      read(PROJECT_ROOT / "tests" / "test_mcp_protocol.cpp"))
        windows = read(PROJECT_ROOT / ".github" / "workflows" / "build-windows-shotcut-ai.yml")
        self.assertIn("tests\\live_generate_smoke.py", windows)
        self.assertIn("--require-voice", windows)
        linux = read(PROJECT_ROOT / ".github" / "workflows" / "check-linux-build.yml")
        self.assertIn("tests/live_generate_smoke.py", linux)
        self.assertIn("- [x] **5.5**", read(PROJECT_ROOT / "docs" / "ROADMAP_SHOTCUT_AI.md"))

    def test_in_the_chat(self):
        dock = flat(read(SRC / "docks" / "coproducerdock.cpp"))
        self.assertIn("const auto generators = Mcp::generatorsPath(script);", dock)
        self.assertIn('tool.name = QStringLiteral("generate_") + tool.name;', dock)
        self.assertIn("m_generators->callTool(m_generatorNames.value(m_activeToolCall.name), "
                      "arguments)", dock)
        self.assertIn("m_chatTools = m_mcpTools + editToolDefinitions() + analysis + generators;",
                      dock)
        self.assertIn("<source>Making it: %1...</source>\n        "
                      "<translation>Creándolo: %1...</translation>",
                      read(PROJECT_ROOT / "translations" / "shotcut_es.ts"))


class TestO1OtherAIs(unittest.TestCase):
    def test_openai_compatible_runner(self):
        source = read(PROJECT_ROOT / "scripts" / "run_ai_evals.py")
        self.assertIn('choices=["anthropic", "openai"]', source)
        self.assertIn('"/chat/completions"', source)
        self.assertIn('{"role": "tool", "tool_call_id": call["id"], "content": text}', source)
        self.assertIn("INVALID_JSON", source)
        self.assertIn('("length", "content_filter")', source)
        # Claude stays the default and the SDK is only needed for it.
        self.assertIn('default="anthropic"', source)
        self.assertIn("anthropic.Anthropic() if options.provider == \"anthropic\" else None",
                      source)
        self.assertIn("--provider openai", read(PROJECT_ROOT / "docs" / "ai-mcp.md"))


class TestM1MatchScript(unittest.TestCase):
    def test_tool_is_listed_and_documented(self):
        source = read(ANALYSIS)
        self.assertIn('tool("match_script", "Match script",', source)
        self.assertIn('if name == "match_script":', source)
        self.assertIn("| `match_script` |", read(PROJECT_ROOT / "docs" / "ai-analysis.md"))
        self.assertIn("match_script", read(PROJECT_ROOT / "ai" / "plugin" / "skills" /
                                           "editor-video" / "SKILL.md"))

    def test_matches_scenes_to_takes(self):
        sys.path.insert(0, str(ANALYSIS.parent))
        import shotcut_analysis as analysis
        with tempfile.TemporaryDirectory(prefix="stage8-") as folder:
            os.environ["SHOTCUT_ANALYSIS_CACHE"] = os.path.join(folder, "cache")
            try:
                media = Path(folder) / "viaje"
                media.mkdir()
                for name in ("playa_atardecer.mp4", "entrevista_ana.mp4", "DSC0042.mp4",
                             "comida.jpg"):
                    (media / name).write_bytes(b"not really media " + name.encode())
                analysis.cache_put(media / "entrevista_ana.mp4", "transcripts", {"segments": [
                    {"start": 0.0, "end": 4.0,
                     "text": "Hola, soy Ana y hoy os enseño cómo preparar el viaje."},
                    {"start": 4.0, "end": 9.5, "text": "Lo más importante es llevar poca maleta."},
                    {"start": 20.0, "end": 26.0,
                     "text": "Y al final del día, las playas del norte son increíbles."}]},
                    "base|auto")
                analysis.cache_put(media / "DSC0042.mp4", "transcripts", {"segments": [
                    {"start": 1.0, "end": 3.0, "text": "Mirad qué paella tan rica nos han puesto"}]},
                    "base|auto")

                class Job:
                    def update(self, *args):
                        pass

                result = analysis.match_script(
                    Job(), analysis.media_files(media, False),
                    ["Ana se presenta y cuenta que va a preparar el viaje",
                     "Consejo: viajar con poca maleta", "Atardecer en la playa",
                     "La comida del viaje: paella", "Un perro corriendo"],
                    {"comida.jpg": "un plato de paella con marisco"}, False, 3)
            finally:
                os.environ.pop("SHOTCUT_ANALYSIS_CACHE", None)
        best = [scene["takes"][0] if scene["takes"] else None for scene in result["scenes"]]
        self.assertEqual(Path(best[0]["path"]).name, "entrevista_ana.mp4")
        self.assertEqual(best[0]["start"], 0.0)
        # The next phrase, not the one the first scene took.
        self.assertEqual(best[1]["start"], 4.0)
        self.assertIn("poca maleta", best[1]["why"])
        self.assertEqual(Path(best[2]["path"]).name, "playa_atardecer.mp4")
        self.assertEqual(best[2]["why"], "file or folder name")
        self.assertEqual(Path(best[3]["path"]).name, "comida.jpg")
        self.assertEqual(best[3]["why"], "your description")
        self.assertIsNone(best[4])
        self.assertEqual(result["unmatched"], [4])
        self.assertIn("contact_sheet", result["next"][0])
        self.assertEqual(result["transcribed_files"], 2)
        # Rough stems join the forms of a word.
        self.assertEqual(analysis.stem("viajar"), analysis.stem("viaje"))
        self.assertEqual(analysis.stem("playas"), analysis.stem("playa"))
        json.dumps(result)


if __name__ == "__main__":
    unittest.main()
