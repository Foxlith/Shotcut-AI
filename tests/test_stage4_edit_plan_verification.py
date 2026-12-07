#!/usr/bin/env python3
"""
test_stage4_edit_plan_verification.py

Stage 4 of docs/analisis-y-rutas-2026-12.md: a whole edit in one call (EditPlan v1).

- S1: src/ai/editplan.* checks a plan with Qt Core only (unit tested by
      tests/test_edit_plan.cpp): errors name their place and say how to fix them
- A1: apply_edit_plan applies it as ONE undo step and leaves nothing when it fails half
      way; dry_run only checks it; the export of the plan is not part of the step
- E1: export_edit_plan gives the project back as a plan (round trip)
- R1: redo keeps the values that the AI gave to filters (the "new filter" mark and the
      parameter command inside a step of the AI)
- V1: five evals in ai/evals, run as one plan and clip by clip in the Linux CI
- D1: documentation, instructions and Spanish texts
"""

import glob
import json
import re
import unittest
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
SRC = PROJECT_ROOT / "src"
TOOLS = SRC / "ai" / "aitools.cpp"
PLAN_CPP = SRC / "ai" / "editplan.cpp"
PLAN_H = SRC / "ai" / "editplan.h"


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
    return flat(source[start:source.index("\n}\n", start)])


class TestS1Validator(unittest.TestCase):
    def test_only_qt_core(self):
        includes = re.findall(r"#include <(\w+)>", read(PLAN_H) + read(PLAN_CPP))
        self.assertFalse([name for name in includes if name.startswith(("QWidget", "QColor", "QGui"))])
        self.assertNotIn("mltcontroller", read(PLAN_CPP))
        cmake = read(PROJECT_ROOT / "tests" / "CMakeLists.txt")
        self.assertIn("add_executable(test_edit_plan", cmake)
        self.assertIn("add_test(NAME edit_plan COMMAND test_edit_plan)", cmake)
        self.assertIn("ai/editplan.cpp ai/editplan.h", read(SRC / "CMakeLists.txt"))

    def test_errors_say_where_and_how(self):
        source = read(PLAN_CPP)
        self.assertIn('QStringLiteral("%1: %2").arg(where, message)', source)
        for hint in ("unknown key; the keys here are %1.",
                     "the timeline has clips: pass \\\"replace\\\"",
                     "a crossfade needs a clip just before this one on the same track.",
                     "Items of a track go in time order",
                     "subtitles are not in EditPlan v1 yet"):
            self.assertIn(hint, source)
        test = read(PROJECT_ROOT / "tests" / "test_edit_plan.cpp")
        for case in ("laysOutClipsInSequence", "reportsEveryProblemWithItsPlace",
                     "crossfadeRules", "addModeContinuesTracks", "modeIsNeededWhenTheTimelineHasClips"):
            self.assertIn("void %s()" % case, test)

    def test_the_server_lets_parse_explain(self):
        # The input schema keeps the allowed values only in the descriptions, so the server
        # does not refuse a plan for its first problem.
        self.assertIn('QJsonObject{{"plan", EditPlan::inputSchema()},', flat(read(TOOLS)))
        relaxed = function(read(PLAN_CPP), "QJsonValue relaxed(")
        self.assertIn('for (const char *key : {"enum", "const", "required", "minimum", "maximum"})',
                      relaxed)


class TestA1Apply(unittest.TestCase):
    def setUp(self):
        self.source = read(TOOLS)

    def test_one_step_or_nothing(self):
        body = tool(self.source, "apply_edit_plan")
        self.assertIn('auto result = edit( tr("Apply edit plan"),', body)
        self.assertIn("true);", body)  # rollbackOnError
        self.assertIn("if (!EditPlan::parse(planJson, planContext(), plan, errors))", body)
        self.assertIn("editing(false, true)", body)
        edit = function(self.source, "Mcp::ToolResult AiTools::edit(")
        self.assertIn("(rollbackOnError && result.isError)", edit)
        # QUndoStack drops an obsolete command without undoing it.
        self.assertIn("if (command->childCount() > 0) command->undo(); command->setObsolete(true);",
                      edit)

    def test_dry_run_and_export(self):
        body = tool(self.source, "apply_edit_plan")
        self.assertIn('summary["valid"] = true;', body)
        self.assertIn("return run([&]() {", body)
        self.assertIn("checkExportTarget(*profile,", body)
        # The export starts after the step.
        self.assertIn("auto exported = run([&]() { return startExport(*profile, exportTarget); });",
                      body)

    def test_uses_the_application(self):
        clip = function(self.source, "int placePlanClip(")
        self.assertIn("timeline()->overwrite(track, position, MLT.XML(producer.get()), false);", clip)
        self.assertIn("new Timeline::AddTransitionCommand(*timeline(), track, clip, item.start, true)",
                      clip)
        self.assertIn("timeline()->fadeIn(track, clip, item.fadeIn);", clip)
        self.assertIn('addFilter(QStringLiteral("audioGain"), {{"level", item.volumeDb}})', clip)
        tracks = function(self.source, "bool preparePlanTracks(")
        self.assertIn("timeline()->remove(track, clip, true);", tracks)
        self.assertIn("timeline()->removeTrack();", tracks)
        self.assertIn("Track %1 is locked: unlock it with set_track first.", tracks)
        apply = function(self.source, "bool applyPlan(")
        self.assertIn("placeTitle(track,", apply)
        self.assertIn("markers->append(marker);", apply)


class TestE1Export(unittest.TestCase):
    def test_round_trip(self):
        source = read(TOOLS)
        self.assertIn("readOnly(),", tool(source, "export_edit_plan"))
        plan = function(source, "QJsonObject projectPlan(")
        # The crossfade's frames go back to the clip before, at that clip's speed (Stage 7).
        self.assertIn('previous["out"] = round3(previous.value("out").toDouble() '
                      '+ seconds(duration) * previousSpeed);', plan)
        self.assertIn("filters()->metadataForService(filter.get())", plan)
        self.assertIn('item["volume_db"]', plan)
        self.assertIn('{"mode", "replace"}', plan)
        smoke = read(PROJECT_ROOT / "tests" / "live_mcp_smoke.py")
        self.assertIn("applying the exported plan rebuilds the same edit", smoke)
        self.assertIn("undo and redo keep the plan's values", smoke)


class TestR1Redo(unittest.TestCase):
    def test_values_survive_redo(self):
        source = read(TOOLS)
        self.assertIn("class ClearNewFilterMarksCommand : public QUndoCommand", source)
        self.assertIn("filter->clear(kNewFilterProperty);", source)
        self.assertIn("stack->push(new ClearNewFilterMarksCommand);",
                      flat(function(source, "Mcp::ToolResult AiTools::edit(")))
        parameters = function(source, "bool setFilterParameters(")
        self.assertIn("dynamic_cast<Filter::UndoParameterCommand *>(", parameters)
        self.assertIn("command->update(it.key());", parameters)
        self.assertIn("filter->startUndoTracking();", parameters)
        add = function(source, "int addLoadedFilter(QmlMetadata *meta, const QJsonObject &parameters, QString &error)\n{")
        self.assertIn("!before.contains(serviceAt(i))", add)
        self.assertIn("const int row = addClipFilter(track,", tool(source, "add_filter"))


class TestV1Evals(unittest.TestCase):
    def test_five_tasks_both_ways(self):
        tasks = [json.loads(read(path)) for path in sorted(glob.glob(str(PROJECT_ROOT / "ai" / "evals" / "*.json")))]
        self.assertGreaterEqual(len(tasks), 5)
        for task in tasks:
            with self.subTest(task=task["id"]):
                self.assertEqual(task["plan"]["version"], 1)
                self.assertTrue(task["checks"])
                self.assertTrue(task["request"])
        # At least five can be compared with the same edit made clip by clip.
        self.assertGreaterEqual(sum(1 for task in tasks if task.get("clip_by_clip")), 5)
        kinds = {check["type"] for task in tasks for check in task["checks"]}
        self.assertTrue({"duration", "clips", "crossfades", "text", "music", "segments",
                         "markers", "fades", "export_done"} <= kinds)
        runner = read(PROJECT_ROOT / "scripts" / "run_edit_plan_evals.py")
        self.assertIn('client.tool("apply_edit_plan", {"plan": plan})', runner)
        self.assertIn("--grade", runner)
        ci = read(PROJECT_ROOT / ".github" / "workflows" / "check-linux-build.yml")
        self.assertIn("python3 scripts/run_edit_plan_evals.py --make-media", ci)
        self.assertIn("ln -sf /usr/bin/melt install/bin/melt-7", ci)


class TestD1Docs(unittest.TestCase):
    def test_documented(self):
        docs = read(PROJECT_ROOT / "docs" / "ai-mcp.md")
        self.assertIn("### EditPlan v1: una edición entera en una llamada", docs)
        self.assertIn("| `apply_edit_plan` |", docs)
        analysis = read(PROJECT_ROOT / "docs" / "analisis-y-rutas-2026-12.md")
        for item in ("4.1", "4.2", "4.3", "4.4", "4.5"):
            self.assertIn("- [x] **%s**" % item, analysis)
        instructions = flat(function(read(TOOLS), "QString AiTools::instructions()"))
        self.assertIn("prefer one EditPlan: apply_edit_plan", instructions)
        spanish = read(PROJECT_ROOT / "translations" / "shotcut_es.ts")
        self.assertIn("<source>Apply edit plan</source>\n        <translation>Aplicar plan de edición</translation>",
                      spanish)


if __name__ == "__main__":
    unittest.main(verbosity=2)
