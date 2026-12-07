#!/usr/bin/env python3
"""
run_edit_plan_evals.py

Edit-plan evals of Shotcut AI (Stage 4.5 of docs/analisis-y-rutas-2026-12.md). Each task
in ai/evals/*.json is a request in plain words with:

- "plan": a reference EditPlan v1 that does it in one call (apply_edit_plan);
- "clip_by_clip" (optional): the same job with the clip tools, one call per change, as an
  AI did it before EditPlan;
- "checks": what the finished timeline must have (duration, clips, crossfades, texts and
  their style, music, segments, markers, fades, filters, speed, loudness, export, or the answer of
  a read-only tool such as review_timeline). ai/evals/RUBRICA.md says how they score.

The runner does each task both ways on a running Shotcut AI, checks the result, counts the
tool calls and undo steps and times them, and puts the timeline back as it was:

    python scripts/run_edit_plan_evals.py --make-media /tmp/evals-media
    python scripts/run_edit_plan_evals.py --media-dir /tmp/evals-media --mode plan
    python scripts/run_edit_plan_evals.py --media-dir DIR --grade my_plan.json --task lo_mejor

--grade checks a plan written by an AI (for example Claude) for one task instead of the
reference: the first step towards evals of the AI itself (Stage 6). Needs an empty
timeline, ffmpeg for --make-media and only the Python standard library. Exit code 0 means
every run passed.
"""

import argparse
import base64
import glob
import json
import os
import subprocess
import sys
import time
import urllib.error
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


class Failure(Exception):
    pass


class Client:
    def __init__(self, url):
        self.url = url
        self.next_id = 0
        self.calls = 0

    def request(self, method, params=None):
        self.next_id += 1
        message = {"jsonrpc": "2.0", "id": self.next_id, "method": method}
        if params is not None:
            message["params"] = params
        request = urllib.request.Request(
            self.url, data=json.dumps(message).encode("utf-8"), method="POST",
            headers={"Content-Type": "application/json",
                     "Accept": "application/json, text/event-stream"})
        with urllib.request.urlopen(request, timeout=300) as response:
            answer = json.loads(response.read())
        if "error" in answer:
            raise Failure("%s: %s" % (method, answer["error"]))
        return answer["result"]

    def tool(self, name, arguments=None, count=True):
        if count:
            self.calls += 1
        result = self.request("tools/call", {"name": name, "arguments": arguments or {}})
        text = "".join(block.get("text", "") for block in result["content"]
                       if block["type"] == "text")
        if result.get("isError"):
            raise Failure("%s: %s" % (name, text))
        return result.get("structuredContent") or json.loads(text[text.index("{"):])


def make_media(folder):
    """Test clips with picture and sound, made with ffmpeg."""
    os.makedirs(folder, exist_ok=True)
    specs = {
        "clip_a.mp4": ["-f", "lavfi", "-i", "testsrc=size=640x360:rate=25:duration=6",
                       "-f", "lavfi", "-i", "sine=frequency=440:duration=6"],
        "clip_b.mp4": ["-f", "lavfi", "-i", "smptebars=size=640x360:rate=25:duration=8",
                       "-f", "lavfi", "-i", "sine=frequency=660:duration=8"],
        "long.mp4": ["-f", "lavfi", "-i", "testsrc2=size=640x360:rate=25:duration=20",
                     "-f", "lavfi", "-i", "sine=frequency=330:duration=20"],
    }
    for name, inputs in specs.items():
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y"] + inputs +
                       ["-shortest", "-c:v", "libx264", "-pix_fmt", "yuv420p", "-c:a", "aac",
                        os.path.join(folder, name)], check=True)
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "lavfi", "-i",
                    "sine=frequency=220:duration=20", "-c:a", "libmp3lame",
                    os.path.join(folder, "music.mp3")], check=True)
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "lavfi", "-i",
                    "testsrc2=size=1280x720", "-frames:v", "1",
                    os.path.join(folder, "photo.png")], check=True)


def substitute(value, names):
    if isinstance(value, str):
        for key, text in names.items():
            value = value.replace("${%s}" % key, text)
        return value
    if isinstance(value, list):
        return [substitute(item, names) for item in value]
    if isinstance(value, dict):
        return {key: substitute(item, names) for key, item in value.items()}
    return value


def placed_items(track):
    """The items of a plan track with their timeline start and end (seconds)."""
    cursor, placed = 0.0, []
    for item in track["items"]:
        if "text" in item:
            start = item["start"]
            end = item.get("end", start + item.get("duration", 3))
        else:
            # in and out are times of the file: at another speed the clip lasts more or less.
            length = (item.get("out", 0) - item.get("in", 0)) / item.get("speed", 1)
            crossfade = item.get("transition_in", {}).get("duration", 0) \
                if item.get("transition_in", {}).get("type") == "crossfade" else 0
            start = cursor - crossfade if crossfade else item.get("start", cursor)
            end = start + length
        placed.append((start, end, item))
        cursor = end
    return placed


def check(task_check, plan, timeline, client):
    """Returns an error message, or None when the check passes."""
    kind = task_check["type"]
    tracks = plan["tracks"]
    video_items = [item for track in tracks if track["type"] == "video"
                   for item in track["items"] if "media" in item]
    texts = [(start, end, item) for track in tracks if track["type"] != "audio"
             for start, end, item in placed_items(track) if "text" in item]
    if kind == "duration":
        seconds = timeline["duration"]["seconds"]
        if not task_check["min"] <= seconds <= task_check["max"]:
            return "lasts %.2f s, not %.2f-%.2f s" % (seconds, task_check["min"], task_check["max"])
    elif kind == "clips":
        if len(video_items) != task_check["count"]:
            return "%d video clips, not %d" % (len(video_items), task_check["count"])
    elif kind == "crossfades":
        found = sum(1 for item in video_items
                    if item.get("transition_in", {}).get("type") == "crossfade")
        if found < task_check["min"]:
            return "%d crossfades, not at least %d" % (found, task_check["min"])
    elif kind == "text":
        matches = [(start, end) for start, end, item in texts
                   if task_check["contains"] in item["text"]]
        if not matches:
            return "no text with %r" % task_check["contains"]
        start = matches[0][0]
        if start > task_check.get("start_max", 1e9) or start < task_check.get("start_min", -1):
            return "%r starts at %.2f s" % (task_check["contains"], start)
        if "style" in task_check:
            style = next(item.get("style", "classic") for _, _, item in texts
                         if task_check["contains"] in item["text"])
            if style != task_check["style"]:
                return "%r has the style %s, not %s" % (task_check["contains"], style,
                                                        task_check["style"])
    elif kind == "music":
        audio = [(start, end, item) for track in tracks if track["type"] == "audio"
                 for start, end, item in placed_items(track)]
        if not audio:
            return "no audio track"
        start, end, item = audio[0]
        if item.get("volume_db", 0) > task_check["volume_db_max"]:
            return "the music is at %s dB" % item.get("volume_db", 0)
        if item.get("fade_out", 0) < task_check["fade_out_min"]:
            return "the music fades out in %s s" % item.get("fade_out", 0)
        if abs(end - task_check["ends_near"]) > task_check["tolerance"]:
            return "the music ends at %.2f s" % end
    elif kind == "segments":
        got = [[item.get("in", 0), item.get("out", 0)] for item in video_items]
        want = task_check["ranges"]
        tolerance = task_check["tolerance"]
        if len(got) != len(want) or any(abs(a - b) > tolerance for g, w in zip(got, want)
                                         for a, b in zip(g, w)):
            return "segments %s, not %s" % (got, want)
    elif kind == "markers":
        markers = plan.get("markers", [])
        if len(markers) < task_check["min"]:
            return "%d markers" % len(markers)
        if "near" in task_check and not any(abs(m["time"] - task_check["near"])
                                            <= task_check["tolerance"] for m in markers):
            return "no marker near %s s" % task_check["near"]
    elif kind == "fades":
        # The video fades in on its first clip and out on its last.
        first = video_items[0] if video_items else {}
        last = video_items[-1] if video_items else {}
        if first.get("fade_in", 0) < task_check["fade_in_min"] \
                or last.get("fade_out", 0) < task_check["fade_out_min"]:
            return "fades %s/%s" % (first.get("fade_in", 0), last.get("fade_out", 0))
    elif kind == "filters":
        index = task_check.get("clip")
        clips = video_items if index is None else video_items[index:index + 1]
        if not any(f["id"] == task_check["contains"] for item in clips
                   for f in item.get("filters", [])):
            return "no %s filter" % task_check["contains"]
    elif kind == "speed":
        index = task_check.get("clip", 0)
        speed = video_items[index].get("speed", 1) if index < len(video_items) else None
        if speed is None or not task_check["min"] <= speed <= task_check["max"]:
            return "clip %d plays at speed %s, not %s-%s" % (index, speed, task_check["min"],
                                                             task_check["max"])
    elif kind == "loudness":
        values = [item.get("loudness_lufs") for track in tracks for item in track["items"]
                  if "media" in item]
        if not values or any(v is None or abs(v - task_check["lufs"]) > task_check["tolerance"]
                             for v in values):
            return "loudness %s, not %s LUFS" % (values, task_check["lufs"])
    elif kind == "tool":
        value = client.tool(task_check["tool"], task_check.get("arguments", {}), count=False)
        for key in task_check["path"].split("."):
            value = value[key]
        if value > task_check.get("max", 1e18) or value < task_check.get("min", -1e18):
            return "%s %s is %s" % (task_check["tool"], task_check["path"], value)
    elif kind == "export_done":
        for _ in range(150):
            jobs = client.tool("get_jobs", count=False)["jobs"]
            if jobs and jobs[-1]["status"] in ("done", "failed", "stopped"):
                break
            time.sleep(2)
        if not jobs or jobs[-1]["status"] != "done":
            return "the export did not finish: %s" % (jobs[-1] if jobs else "no job")
    else:
        return "unknown check %r" % kind
    return None


def save_run(client, folder, name):
    """The plan and a contact sheet of a finished run, to look at later."""
    try:
        plan = client.tool("export_edit_plan", count=False)["plan"]
        with open(os.path.join(folder, name + ".plan.json"), "w", encoding="utf-8") as out:
            json.dump(plan, out, indent=1, ensure_ascii=False)
        result = client.request("tools/call", {"name": "render_preview",
                                               "arguments": {"count": 8}})
        for block in result["content"]:
            if block["type"] == "image":
                with open(os.path.join(folder, name + ".jpg"), "wb") as out:
                    out.write(base64.b64decode(block["data"]))
    except (Failure, KeyError, OSError) as error:
        print("  (could not save %s: %s)" % (name, error))


def last_audio(client):
    tracks = client.tool("get_timeline", count=False)["tracks"]
    codes = [track["code"] for track in tracks if track["type"] == "audio"]
    if not codes:
        raise Failure("no audio track")
    return codes[-1]


def run_task(client, task, mode, names, plan_override=None):
    client.calls = 0
    begun = time.monotonic()
    if mode == "plan":
        plan = plan_override or substitute(task["plan"], names)
        client.tool("apply_edit_plan", {"plan": plan})
    else:
        for step in substitute(task["clip_by_clip"], names):
            arguments = dict(step["arguments"])
            if arguments.get("track") == "@last_audio":
                arguments["track"] = last_audio(client)
            client.tool(step["tool"], arguments)
    seconds = time.monotonic() - begun
    calls = client.calls
    plan = client.tool("export_edit_plan", count=False)["plan"]
    timeline = client.tool("get_timeline", count=False)
    problems = [message for message in (check(item, plan, timeline, client)
                                        for item in task["checks"]) if message]
    return {"task": task["id"], "mode": mode, "passed": not problems, "problems": problems,
            "calls": calls, "seconds": round(seconds, 2)}


def reset(client, start):
    """Undoes the steps of a run until the timeline is as it was; returns how many."""
    steps = 0
    for _ in range(60):
        if client.tool("get_timeline", count=False)["tracks"] == start:
            return steps
        state = client.tool("get_state", count=False)
        if not state["undo"]["can_undo"]:
            break
        client.tool("undo", count=False)
        steps += 1
    raise Failure("could not put the timeline back after %d undo steps" % steps)


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--url", default=os.environ.get("SHOTCUT_AI_URL",
                                                        "http://127.0.0.1:9999/mcp"))
    parser.add_argument("--evals", default=os.path.join(ROOT, "ai", "evals"))
    parser.add_argument("--media-dir", help="Folder with clip_a.mp4, clip_b.mp4, long.mp4 "
                                            "and music.mp3 as Shotcut AI sees it.")
    parser.add_argument("--make-media", metavar="DIR", help="Make the test media in DIR.")
    parser.add_argument("--out-dir", help="Where exports go (default: the media folder).")
    parser.add_argument("--mode", choices=["plan", "clip_by_clip", "both"], default="both")
    parser.add_argument("--task", help="Only this task (its id).")
    parser.add_argument("--grade", metavar="PLAN", help="Check this EditPlan (JSON) for --task.")
    parser.add_argument("--report", help="Write the results as JSON here.")
    parser.add_argument("--save-dir", help="Keep each result here: the plan (JSON) and a "
                                           "contact sheet of the video (JPEG).")
    options = parser.parse_args()

    if options.make_media:
        make_media(options.make_media)
        options.media_dir = options.media_dir or options.make_media
    if not options.media_dir:
        parser.error("--media-dir or --make-media is needed")
    media = os.path.abspath(options.media_dir)
    names = {"media": media, "out": os.path.abspath(options.out_dir or media)}
    tasks = [json.load(open(path, encoding="utf-8"))
             for path in sorted(glob.glob(os.path.join(options.evals, "*.json")))]
    if options.task:
        tasks = [task for task in tasks if task["id"] == options.task]
    if not tasks:
        parser.error("no task found")
    if options.grade and len(tasks) != 1:
        parser.error("--grade needs --task")
    modes = ["plan", "clip_by_clip"] if options.mode == "both" else [options.mode]
    if options.grade:
        modes = ["plan"]
    if options.save_dir:
        os.makedirs(options.save_dir, exist_ok=True)

    client = Client(options.url)
    results = []
    try:
        client.request("initialize", {"protocolVersion": "2025-06-18", "capabilities": {},
                                      "clientInfo": {"name": "edit-plan-evals", "version": "1"}})
        start = client.tool("get_timeline", count=False)["tracks"]
        if any(clip for track in start for clip in track["clips"]):
            raise Failure("the timeline has clips: start from a new project")
        for task in tasks:
            for mode in modes:
                if mode == "clip_by_clip" and "clip_by_clip" not in task:
                    continue
                override = json.load(open(options.grade, encoding="utf-8")) \
                    if options.grade else None
                try:
                    result = run_task(client, task, mode, names, override)
                except Failure as error:
                    result = {"task": task["id"], "mode": mode, "passed": False,
                              "problems": [str(error)], "calls": client.calls, "seconds": 0}
                if options.save_dir:
                    save_run(client, options.save_dir, "%s.%s" % (task["id"], mode))
                result["undo_steps"] = reset(client, start)
                results.append(result)
                print("%-4s %-22s %-13s %2d calls %2d undo steps %6.2f s  %s"
                      % ("ok" if result["passed"] else "FAIL", task["id"], mode,
                         result["calls"], result["undo_steps"], result["seconds"],
                         "; ".join(result["problems"])))
    except (Failure, urllib.error.URLError, OSError) as error:
        print("FAILED: %s" % error)
        return 1

    for mode in modes:
        runs = [result for result in results if result["mode"] == mode]
        print("%s: %d/%d passed, %d tool calls, %d undo steps, %.1f s"
              % (mode, sum(r["passed"] for r in runs), len(runs),
                 sum(r["calls"] for r in runs), sum(r["undo_steps"] for r in runs),
                 sum(r["seconds"] for r in runs)))
    if options.report:
        with open(options.report, "w", encoding="utf-8") as report:
            json.dump(results, report, indent=1, ensure_ascii=False)
    return 0 if all(result["passed"] for result in results) else 1


if __name__ == "__main__":
    sys.exit(main())
