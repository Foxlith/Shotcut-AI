#!/usr/bin/env python3
"""
test_stage7_speed_color_verification.py

Stage 7 of docs/analisis-y-rutas-2026-12.md: items 3.6 (speed) and 3.8 (color) of
docs/ROADMAP_SHOTCUT_AI.md.

- P1: set_clip_speed does what the Speed field of a clip's Properties does (a timewarp
      producer, the same part of the file, filters kept and moved to fit), in one undo step,
      with ripple
- P2: speed_ramp splits the clip into short parts, each at its speed, so it works with any
      file (Time Remap refuses files with B-frames and opens a dialog)
- P3: EditPlan clips take speed and keep_pitch; export_edit_plan gives the speed back with
      in and out as times of the file
- C1: adjust_color sets Shotcut's Brightness, Contrast, Saturation, White Balance and LUT (3D)
      filters on a clip or on the whole video, with the values of their panels
- C2: EditPlan clips take a grade object that becomes the same filters
- F1: setting an integer where a filter holds a fraction changes it (QmlFilter::set(int)
      compares with get_int)
"""

import re
import unittest
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent
SRC = PROJECT_ROOT / "src"
TOOLS = SRC / "ai" / "aitools.cpp"
EDITPLAN = SRC / "ai" / "editplan.cpp"
EDITPLAN_H = SRC / "ai" / "editplan.h"
SPANISH = PROJECT_ROOT / "translations" / "shotcut_es.ts"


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


class TestP1Speed(unittest.TestCase):
    def setUp(self):
        self.source = read(TOOLS)

    def test_speed_producer_is_the_one_of_the_properties(self):
        body = function(self.source, "std::unique_ptr<Mlt::Producer> speedProducer(")
        self.assertIn('QStringLiteral("timewarp:%1:%2")', body)
        self.assertIn('number.set("speed", speed);', body)
        self.assertIn("new Mlt::Chain(MLT.profile(), path.toUtf8().constData())", body)
        self.assertIn('producer->set(kShotcutProducerProperty, "avformat");', body)
        self.assertIn('producer->set("warp_pitch", keepPitch ? 1 : 0);', body)

    def test_change_clip_speed(self):
        body = function(self.source, "bool changeClipSpeed(")
        self.assertIn("Util::passProducerProperties(before, after.get());", body)
        self.assertIn("Mlt::Controller::copyFilters(*before, *after, false, MLT.FILTER_INDEX_ALL);",
                      body)
        self.assertIn("const double ratio = oldSpeed / speed;", body)
        self.assertIn("MLT.adjustClipFilters(*after,", body)
        self.assertIn("new Timeline::UpdateCommand(*timeline(), track, clip, info->start);", body)
        self.assertIn("command->setRipple(ripple);", body)
        self.assertIn("command->setRippleAllTracks(false);", body)
        self.assertIn("MLT.isImageProducer(before)", body)
        self.assertIn("void setRipple(bool ripple) { m_ripple = ripple; }",
                      read(SRC / "commands" / "timelinecommands.h"))

    def test_set_clip_speed_tool(self):
        body = tool(self.source, "set_clip_speed")
        self.assertIn('edit(tr("Set clip speed"),', body)
        self.assertIn("editing(true),", body)
        self.assertIn('arguments.value("ripple").toBool(true)', body)
        self.assertIn("EditPlan::kMinSpeed", body)
        self.assertIn("constexpr double kMinSpeed = 0.1;", read(EDITPLAN_H))
        self.assertIn("constexpr double kMaxSpeed = 20.0;", read(EDITPLAN_H))

    def test_clip_file_of_a_clip_at_another_speed(self):
        body = function(self.source, "QString clipResource(const QModelIndex &index)")
        self.assertIn('QLatin1String("timewarp")', body)
        self.assertIn("resource.mid(colon + 1)", body)
        self.assertNotIn("index.data(MultitrackModel::ResourceRole)",
                         flat(self.source).replace(body, ""))


class TestP2Ramp(unittest.TestCase):
    def test_speed_ramp_splits_the_clip(self):
        body = tool(read(TOOLS), "speed_ramp")
        self.assertIn('edit(tr("Speed ramp"),', body)
        self.assertIn("timeline()->split(track, clip, start + parts.at(i).from)", body)
        self.assertIn("changeClipSpeed(track, clip + i,", body)
        self.assertIn("qBound(2, int(std::lround((to - from) / (fps / 4.0))), 8)", body)
        self.assertIn('{"duration_after",', body)
        self.assertNotIn("timeremap", body)


class TestP3PlanSpeed(unittest.TestCase):
    def test_parse(self):
        source = read(EDITPLAN)
        self.assertNotIn('"speed changes are not in EditPlan v1."', source)
        self.assertIn('check.number(json, "speed", where, kMinSpeed, kMaxSpeed, item.speed)',
                      source)
        self.assertIn("item.length = qMax(1, int(std::lround((end - in) / item.speed)));", source)
        self.assertIn('"a still image has no speed', source)
        self.assertIn('check.boolean(json, "keep_pitch", where, item.keepPitch);', source)

    def test_apply_and_export(self):
        source = read(TOOLS)
        place = function(source, "int placePlanClip(int track, const EditPlan::Item &item")
        self.assertIn("speedProducer(QFileInfo(item.path).absoluteFilePath(),", place)
        self.assertIn("qRound(item.in / item.speed)", place)
        plan = function(source, "QJsonObject projectPlan(QStringList &warnings)")
        self.assertIn('item["in"] = round3(seconds(in) * speed);', plan)
        self.assertIn('item["speed"] = round3(speed);', plan)
        self.assertIn("seconds(duration) * previousSpeed", plan)
        self.assertNotIn("EditPlan v1 does not keep speed", plan)


class TestC1Color(unittest.TestCase):
    def test_adjust_color_tool(self):
        body = tool(read(TOOLS), "adjust_color")
        self.assertIn('edit(tr("Adjust color"),', body)
        self.assertIn("EditPlan::colorFilters(color, changes, error)", body)
        self.assertIn("addOutputFilter(change.id, change.params, error)", body)
        self.assertIn("addClipFilter(track, clip, change.id, change.params, error)", body)
        self.assertIn("loadedFilterRow(change.id)", body)
        self.assertIn('loadedFilterRow(QStringLiteral("avfilter.lut3d"))', body)
        # The schema comes before add(): measured, less Kelvin gives a warmer picture.
        self.assertIn("less warms the picture (orange), more cools it (blue)", read(TOOLS))

    def test_values_of_the_panels(self):
        body = function(read(EDITPLAN), "bool colorFilters(")
        self.assertIn('{"level", 1.0 + value / 100.0}', body)
        self.assertIn("(1.0 - level) * 2.0", flat(body).replace("( ", "("))
        self.assertIn('{"0", (100.0 + value) / 800.0}', body)
        self.assertIn('{{"0", "#7f7f7f"}, {"1", value / 15000.0}}', body)
        self.assertIn('{"av.interp", "tetrahedral"}', body)
        # The same factors as the panels of the filters.
        filters = SRC / "qml" / "filters"
        self.assertIn("property real frei0rMaximum: 800", read(filters / "saturation" / "ui_frei0r.qml"))
        self.assertIn("tempScale = 15000;", read(filters / "white" / "ui.qml"))
        self.assertIn("property double gainFactor: 2", read(filters / "contrast" / "ui.qml"))


class TestC2PlanGrade(unittest.TestCase):
    def test_grade(self):
        source = read(EDITPLAN)
        self.assertIn('colorFilters(json.value("grade").toObject(), item.filters, error)', source)
        self.assertIn('"grade": {"type": "object"', source)


class TestF1FractionValues(unittest.TestCase):
    def test_integer_over_a_fraction(self):
        body = function(read(TOOLS), "bool setFilterValues(")
        self.assertIn("service.get_double(key.constData()) != service.get_int(key.constData())",
                      body)
        self.assertIn("&& !fractionNow)", body)


class TestEverywhere(unittest.TestCase):
    def test_translations_chat_and_docs(self):
        spanish = read(SPANISH)
        for source, translation in (("Set clip speed", "Cambiar la velocidad del clip"),
                                    ("Speed ramp", "Rampa de velocidad"),
                                    ("Adjust color", "Ajustar el color")):
            self.assertIn("<source>%s</source>\n        <translation>%s</translation>"
                          % (source, translation), spanish)
        dock = read(SRC / "docks" / "coproducerdock.cpp")
        core = re.search(r"const QStringList kCoreEditTools\{(.*?)\};", dock, re.S).group(1)
        self.assertIn('"set_clip_speed"', core)
        self.assertIn('"adjust_color"', core)
        self.assertIn("speed_ramp changes its speed gradually", flat(read(TOOLS)))
        roadmap = read(PROJECT_ROOT / "docs" / "ROADMAP_SHOTCUT_AI.md")
        self.assertIn("- [x] **3.6**", roadmap)
        self.assertIn("- [x] **3.8**", roadmap)
        docs = read(PROJECT_ROOT / "docs" / "ai-mcp.md")
        for name in ("set_clip_speed", "speed_ramp", "adjust_color"):
            self.assertIn("`%s`" % name, docs)


if __name__ == "__main__":
    unittest.main()
