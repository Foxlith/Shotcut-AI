#!/usr/bin/env python3
"""
live_mcp_smoke.py

Live check of the AI agent server of a running Shotcut AI (Phase 8). It talks MCP over
HTTP like Claude Code or OpenCode, optionally through the stdio bridge like Claude
Desktop, and edits the open project like an AI agent would:

    python tests/live_mcp_smoke.py                      # every check, needs --media
    python tests/live_mcp_smoke.py --read-only          # no change to the project
    python tests/live_mcp_smoke.py --media clip.mp4     # edit: add, split, filter, undo
    python tests/live_mcp_smoke.py --bridge share/shotcut/mcp/shotcut_mcp_bridge.py

Only the Python standard library is needed. Exit code 0 means every check passed.
It is not part of `run_e2e_tests.py --fast` because it needs the application open.
"""

import argparse
import base64
import json
import os
import subprocess
import sys
import urllib.error
import urllib.request

REQUIRED_TOOLS = {
    "get_state", "get_timeline", "get_playlist", "get_frame", "list_actions", "list_filters",
    "get_clip_filters", "play", "pause", "seek", "step", "undo", "redo", "run_action",
    "open_media", "add_to_playlist", "open_project", "save_project", "append_clip",
    "insert_clip", "overwrite_clip", "split_clip", "remove_clip", "move_clip", "trim_clip",
    "set_fade", "add_track", "set_track", "select_clips", "add_filter", "set_filter_param",
    "set_filter_enabled", "remove_filter",
    # Stage 3: finishing a video.
    "export_video", "get_jobs", "add_transition", "add_title", "set_volume", "normalize_audio",
    "add_marker", "list_markers",
    # Stage 4: a whole edit in one call.
    "apply_edit_plan", "export_edit_plan",
    # Stage 6: review, subtitles and vertical video.
    "render_preview", "review_timeline", "add_subtitles", "reframe_vertical",
    # Stage 7: speed and color.
    "set_clip_speed", "speed_ramp", "adjust_color",
    # Stage 8: framing.
    "ken_burns", "picture_in_picture",
}


class Failure(Exception):
    pass


class HttpClient:
    def __init__(self, url):
        self.url = url
        self.next_id = 0

    def post(self, message, headers=None):
        request = urllib.request.Request(
            self.url, data=json.dumps(message).encode("utf-8"), method="POST",
            headers=dict({"Content-Type": "application/json",
                          "Accept": "application/json, text/event-stream"}, **(headers or {})))
        try:
            with urllib.request.urlopen(request, timeout=120) as response:
                body = response.read()
                return response.status, json.loads(body) if body else None
        except urllib.error.HTTPError as error:
            return error.code, None

    def request(self, method, params=None):
        self.next_id += 1
        message = {"jsonrpc": "2.0", "id": self.next_id, "method": method}
        if params is not None:
            message["params"] = params
        status, response = self.post(message)
        if status != 200 or not response:
            raise Failure("%s: HTTP %s" % (method, status))
        if "error" in response:
            raise Failure("%s: %s" % (method, response["error"]))
        return response["result"]

    def notify(self, method):
        return self.post({"jsonrpc": "2.0", "method": method})[0]


class BridgeClient:
    """The same requests through the stdio bridge, as Claude Desktop sends them."""

    def __init__(self, bridge, url, python=None):
        environment = dict(os.environ, SHOTCUT_AI_URL=url)
        self.process = subprocess.Popen([python or sys.executable, bridge], stdin=subprocess.PIPE,
                                        stdout=subprocess.PIPE, env=environment,
                                        text=True, encoding="utf-8")
        self.next_id = 0

    def request(self, method, params=None):
        self.next_id += 1
        message = {"jsonrpc": "2.0", "id": self.next_id, "method": method}
        if params is not None:
            message["params"] = params
        self.process.stdin.write(json.dumps(message) + "\n")
        self.process.stdin.flush()
        while True:
            line = self.process.stdout.readline()
            if not line:
                raise Failure("The bridge stopped")
            response = json.loads(line)
            if response.get("id") == self.next_id:
                break
        if "error" in response:
            raise Failure("%s: %s" % (method, response["error"]))
        return response["result"]

    def notify(self, method):
        self.process.stdin.write(json.dumps({"jsonrpc": "2.0", "method": method}) + "\n")
        self.process.stdin.flush()

    def close(self):
        self.process.stdin.close()
        self.process.wait(timeout=10)


def tool(client, name, arguments=None, expect_error=False):
    result = client.request("tools/call", {"name": name, "arguments": arguments or {}})
    texts = [block["text"] for block in result["content"] if block["type"] == "text"]
    if result.get("isError") != expect_error:
        raise Failure("%s(%s): %s" % (name, json.dumps(arguments), texts[:1]))
    data = result.get("structuredContent")
    if data is None and texts:
        try:
            data = json.loads(texts[0])
        except ValueError:
            data = texts[0]
    return data, result


def check(condition, message):
    if not condition:
        raise Failure(message)
    print("  ok  " + message)


REQUIRED_PROMPTS = {"make_video", "remove_silences", "cut_to_music", "transcribe_speech",
                    "explain_project", "review_video", "prepare_for_youtube"}


def handshake(client, label):
    result = client.request("initialize", {"protocolVersion": "2025-06-18", "capabilities": {},
                                           "clientInfo": {"name": "live_mcp_smoke", "version": "1"}})
    check(result["protocolVersion"] == "2025-06-18", "%s: initialize negotiates 2025-06-18" % label)
    check(result["serverInfo"]["name"] == "shotcut-ai", "%s: server is shotcut-ai" % label)
    client.notify("notifications/initialized")
    tools = {entry["name"]: entry for entry in client.request("tools/list")["tools"]}
    missing = REQUIRED_TOOLS - set(tools)
    check(not missing, "%s: tools/list has the %d tools (missing: %s)"
          % (label, len(REQUIRED_TOOLS), sorted(missing) or "none"))
    # Phase 10: ready-made requests and instructions for people who do not edit video.
    check("prompts" in result["capabilities"], "%s: the server offers prompts" % label)
    check("plain words" in result.get("instructions", ""),
          "%s: the instructions ask for plain words" % label)
    prompts = {entry["name"] for entry in client.request("prompts/list")["prompts"]}
    check(REQUIRED_PROMPTS <= prompts, "%s: prompts/list has %d prompts" % (label, len(prompts)))
    text = client.request("prompts/get", {"name": "make_video",
                                          "arguments": {"duration": "30 s"}})
    text = text["messages"][0]["content"]["text"]
    check("30 s" in text, "%s: prompts/get make_video gives the request" % label)
    return tools


def read_only_checks(client, url):
    state, _ = tool(client, "get_state")
    check("project" in state and "player" in state and "timeline" in state, "get_state")
    timeline, _ = tool(client, "get_timeline")
    check(isinstance(timeline.get("tracks"), list), "get_timeline lists %d track(s)"
          % len(timeline["tracks"]))
    tool(client, "get_playlist")
    actions, _ = tool(client, "list_actions")
    check(actions["count"] > 50, "list_actions: %d actions" % actions["count"])
    filters, _ = tool(client, "list_filters", {"type": "video"})
    check(filters["count"] > 10, "list_filters: %d video filters" % filters["count"])
    filters, _ = tool(client, "list_filters", {"type": "audio"})
    check(filters["count"] > 5, "list_filters: %d audio filters" % filters["count"])
    tool(client, "seek", {"position": -1}, expect_error=True)
    print("  ok  invalid arguments are tool errors")
    if state["player"]["duration"]["frames"] > 0:
        frame, result = tool(client, "get_frame", {"width": 320})
        images = [block for block in result["content"] if block["type"] == "image"]
        check(images and len(base64.b64decode(images[0]["data"])) > 500,
              "get_frame returns a %dx%d image" % (frame["width"], frame["height"]))
    # Security: a web page (foreign Origin) is refused.
    status = HttpClient(url).post({"jsonrpc": "2.0", "id": 1, "method": "ping"},
                                  {"Origin": "http://evil.example"})[0]
    check(status == 403, "a foreign Origin gets HTTP 403")
    return state


def editing_checks(client, media):
    before, _ = tool(client, "get_state")
    added, _ = tool(client, "add_to_playlist", {"paths": [os.path.abspath(media)]})
    index = added["added"][-1]["index"]
    check(added["added"], "add_to_playlist adds %s" % os.path.basename(media))
    appended, _ = tool(client, "append_clip", {"playlist_index": index})
    track, clip = appended["track"], appended["clip"]
    check(clip["duration"] > 0, "append_clip adds a %.2f s clip on track %d"
          % (clip["duration"], track))
    middle = round((clip["start"] + clip["end"]) / 2, 3)
    split, _ = tool(client, "split_clip", {"track": track, "clip": clip["index"],
                                           "position": middle})
    check(len(split["clips"]) == 2, "split_clip at %.3f s makes two clips" % middle)
    filters, _ = tool(client, "list_filters", {"query": "brightness", "type": "video"})
    if filters["filters"]:
        filter_id = filters["filters"][0]["id"]
        added_filter, _ = tool(client, "add_filter", {"track": track, "clip": clip["index"],
                                                      "filter_id": filter_id})
        check(added_filter["filter"]["id"] == filter_id, "add_filter adds %s" % filter_id)
        tool(client, "undo")
    # Stage 3: the two halves get a crossfade, a title, a volume and a marker; each is one
    # undo step.
    tool(client, "add_transition", {"track": track, "clip": 1, "duration": 0.2})
    check(any(c.get("transition") for c in tool(client, "get_timeline", {"track": track})[0]
              ["tracks"][0]["clips"]), "add_transition makes a crossfade between the halves")
    titled, _ = tool(client, "add_title", {"text": "Shotcut AI", "start": 0, "duration": 1,
                                           "position": "bottom"})
    check(titled["clip"]["duration"] > 0, "add_title puts a title on track %d" % titled["track"])
    volume, _ = tool(client, "set_volume", {"track": track, "clip": 0, "gain_db": -6})
    check(float(volume["filter"]["parameters"]["level"]) == -6, "set_volume sets -6 dB")
    tool(client, "add_marker", {"time": 0, "text": "start"})
    markers, _ = tool(client, "list_markers")
    check(len(markers["markers"]) >= 1, "add_marker and list_markers")
    jobs, _ = tool(client, "get_jobs")
    check(isinstance(jobs["jobs"], list), "get_jobs lists %d job(s)" % len(jobs["jobs"]))
    for _ in range(4):
        tool(client, "undo")
    tool(client, "seek", {"position": middle, "target": "project"})
    tool(client, "get_frame", {"width": 320})
    state, _ = tool(client, "get_state")
    # "AI: ..." in English; translated in other languages ("IA: ..." in Spanish).
    check(state["undo"]["undo"].startswith(("AI: ", "IA: ")), "the last step is named %r"
          % state["undo"]["undo"])
    # Split, append and add to playlist.
    for _ in range(3):
        tool(client, "undo")
    after, _ = tool(client, "get_state")
    check(after["playlist"]["items"] == before["playlist"]["items"]
          and after["timeline"]["tracks"] == before["timeline"]["tracks"],
          "undo returns the playlist and the timeline to the start")


def plan_without_ids(plan):
    """A plan with paths instead of media ids, to compare two exports."""
    paths = {key: value["path"] for key, value in plan.get("media", {}).items()}
    copy = json.loads(json.dumps(plan))
    copy.pop("media", None)
    for track in copy["tracks"]:
        for item in track["items"]:
            if "media" in item:
                item["media"] = paths[item["media"]]
    return copy


def edit_plan_checks(client, media):
    """Stage 4: a whole edit as one EditPlan, one undo step, and back as a plan."""
    before, _ = tool(client, "get_timeline")
    path = os.path.abspath(media)
    probe, _ = tool(client, "apply_edit_plan", {"dry_run": True, "plan": {
        "version": 1, "mode": "replace",
        "tracks": [{"type": "video", "items": [{"media": path}]}]}})
    length = probe["tracks"][0]["items"][0]["out"]
    check(probe.get("valid") and length > 0, "apply_edit_plan dry_run: %s is %.2f s"
          % (os.path.basename(media), length))
    after_dry, _ = tool(client, "get_timeline")
    check(after_dry["tracks"] == before["tracks"], "dry_run changes nothing")
    half = round(length / 2, 3)
    plan = {"version": 1, "mode": "replace",
            "media": {"clip": {"path": path}},
            "tracks": [
                {"type": "video", "items": [
                    {"media": "clip", "in": 0, "out": half, "fade_in": 0.2},
                    {"media": "clip", "in": half, "out": length,
                     "transition_in": {"type": "crossfade", "duration": round(min(0.2, half / 4), 3)}}]},
                {"type": "text", "items": [{"text": "Shotcut AI", "start": 0, "duration": 1,
                                            "position": "bottom"}]},
                {"type": "audio", "items": [{"media": "clip", "out": half, "volume_db": -6}]}],
            "markers": [{"time": half, "text": "middle"}]}
    wrong, _ = tool(client, "apply_edit_plan", {"plan": dict(plan, tracks=[
        {"type": "video", "items": [{"media": "clip", "out": length + 60, "fadein": 1}]}])},
        expect_error=True)
    check("tracks[0].items[0]" in str(wrong), "a wrong plan is refused with where to fix it")
    applied, _ = tool(client, "apply_edit_plan", {"plan": plan})
    codes = [track["code"] for track in applied["timeline"]["tracks"]]
    check(sorted(codes) == ["A1", "V1", "V2"], "apply_edit_plan builds V1, V2 and A1 (%s)"
          % ", ".join(codes))
    exported, _ = tool(client, "export_edit_plan")
    first = exported["plan"]
    video = first["tracks"][0]["items"]
    check(len(video) == 2 and video[1].get("transition_in", {}).get("type") == "crossfade",
          "export_edit_plan gives back both clips and the crossfade")
    check(first["tracks"][2]["items"][0].get("volume_db") == -6
          and first["tracks"][1]["items"][0].get("text") == "Shotcut AI",
          "export_edit_plan gives back the volume and the text")
    tool(client, "apply_edit_plan", {"plan": first})
    again, _ = tool(client, "export_edit_plan")
    check(plan_without_ids(again["plan"]) == plan_without_ids(first),
          "applying the exported plan rebuilds the same edit")
    tool(client, "undo")
    tool(client, "redo")
    redone, _ = tool(client, "export_edit_plan")
    check(plan_without_ids(redone["plan"]) == plan_without_ids(first),
          "undo and redo keep the plan's values")
    state, _ = tool(client, "get_state")
    check(state["undo"]["undo"].startswith(("AI: ", "IA: ")), "the plan is one step named %r"
          % state["undo"]["undo"])
    tool(client, "undo")
    tool(client, "undo")
    after, _ = tool(client, "get_timeline")
    check(after["tracks"] == before["tracks"], "two undo steps return the timeline to the start")


def review_checks(client, media):
    """Stage 6: review the edit, subtitles, and the vertical version's safety."""
    before, _ = tool(client, "get_timeline")
    path = os.path.abspath(media)
    probe, _ = tool(client, "apply_edit_plan", {"dry_run": True, "plan": {
        "version": 1, "mode": "replace", "tracks": [{"type": "video", "items": [{"media": path}]}]}})
    length = probe["tracks"][0]["items"][0]["out"]
    third = round(length / 3, 3)
    # A gap of one third between two pieces: black that the review must find.
    tool(client, "apply_edit_plan", {"plan": {"version": 1, "mode": "replace", "tracks": [
        {"type": "video", "items": [{"media": path, "out": third},
                                    {"media": path, "in": third, "out": 2 * third,
                                     "start": 2 * third}]},
        {"type": "text", "items": [{"text": "Shotcut AI", "start": 0, "duration": 2,
                                    "style": "bold"}]}]}})
    review, _ = tool(client, "review_timeline")
    black = [issue for issue in review["issues"] if issue["type"] == "black"]
    check(black and abs(black[0]["start"] - third) < 0.1,
          "review_timeline finds the black gap at %.2f s" % third)
    preview, result = tool(client, "render_preview", {"count": 4})
    images = [block for block in result["content"] if block["type"] == "image"]
    check(len(preview["frames"]) == 4 and images
          and len(base64.b64decode(images[0]["data"])) > 1000,
          "render_preview returns a contact sheet of 4 frames")
    added, _ = tool(client, "add_subtitles", {"items": [
        {"start": 0, "end": third, "text": "uno dos tres cuatro"}],
        "style": "classic", "words_per_item": 2})
    check(added["items"] == 2, "add_subtitles splits the text into 2 pieces")
    state, _ = tool(client, "get_state")
    check(state["undo"]["undo"].startswith(("AI: ", "IA: ")), "the subtitles are one step")
    unsaved, _ = tool(client, "reframe_vertical", expect_error=True)
    check("save" in str(unsaved).lower(), "reframe_vertical asks to save the project first")
    tool(client, "undo")
    tool(client, "undo")
    after, _ = tool(client, "get_timeline")
    check(after["tracks"] == before["tracks"], "undo returns the timeline to the start")


def speed_color_checks(client, media):
    """Stage 7: speed, a speed ramp and color, each one step that undo takes back."""
    before, _ = tool(client, "get_timeline")
    path = os.path.abspath(media)
    probe, _ = tool(client, "apply_edit_plan", {"dry_run": True, "plan": {
        "version": 1, "mode": "replace", "tracks": [{"type": "video", "items": [{"media": path}]}]}})
    length = probe["tracks"][0]["items"][0]["out"]
    piece = round(min(length, 4.0), 3)
    # 2 s of the file at 2x and the same at 0.5x: 1 s and 4 s on the timeline.
    plan, _ = tool(client, "apply_edit_plan", {"dry_run": True, "plan": {
        "version": 1, "mode": "replace", "tracks": [{"type": "video", "items": [
            {"media": path, "out": piece / 2, "speed": 2},
            {"media": path, "out": piece / 2, "speed": 0.5, "grade": {"saturation": -100}}]}]}})
    items = plan["tracks"][0]["items"]
    check(abs(items[0]["end"] - piece / 4) < 0.08 and abs(items[1]["end"] - piece * 1.25) < 0.08,
          "a plan with speed: %.2f s at 2x and at 0.5x" % (piece / 2))
    tool(client, "apply_edit_plan", {"plan": {"version": 1, "mode": "replace", "tracks": [
        {"type": "video", "items": [{"media": path, "out": piece}, {"media": path, "out": 1}]}]}})
    faster, _ = tool(client, "set_clip_speed", {"track": "V1", "clip": 0, "speed": 2})
    check(abs(faster["clip"]["duration"] - piece / 2) < 0.08 and faster["clip"]["speed"] == 2,
          "set_clip_speed 2 halves the clip and keeps its media")
    timeline, _ = tool(client, "get_timeline")
    check(abs(timeline["tracks"][0]["clips"][1]["start"] - faster["clip"]["end"]) < 0.01,
          "the next clip moves up (ripple)")
    exported, _ = tool(client, "export_edit_plan")
    check(exported["plan"]["tracks"][0]["items"][0].get("speed") == 2,
          "export_edit_plan keeps the speed")
    tool(client, "undo")
    ramp, _ = tool(client, "speed_ramp", {"track": "V1", "clip": 0, "points": [
        {"time": 0, "speed": 1}, {"time": piece / 2, "speed": 0.5}]})
    check(len(ramp["parts"]) >= 3 and ramp["duration_after"] > ramp["duration_before"],
          "speed_ramp splits the clip into %d parts and slows it down" % len(ramp["parts"]))
    tool(client, "undo")
    color, _ = tool(client, "adjust_color", {"track": "V1", "clip": 0, "saturation": -100,
                                            "temperature": 4000})
    ids = [f["id"] for f in color["filters"]]
    check(ids == ["frei0r.saturat0r", "frei0r.colgate"]
          and float(color["filters"][0]["parameters"]["0"]) == 0,
          "adjust_color adds Saturation (black and white) and White Balance")
    moving, _ = tool(client, "ken_burns", {"track": "V1", "clip": 0, "effect": "zoom_in"})
    rect = moving["filter"]["parameters"]["transition.rect"]
    check(rect.startswith("0=0.000%/0.000%:100.000%x100.000%;") and "115.000%" in rect,
          "ken_burns keys a slow zoom in Size, Position & Rotate")
    small, _ = tool(client, "picture_in_picture", {"track": "V1", "clip": 1, "corner": "top_left"})
    check("Nothing is under" in small.get("note", "")
          and small["filter"]["parameters"]["transition.fill"] == "1",
          "picture_in_picture frames the clip and warns that nothing is under it")
    tool(client, "undo")
    tool(client, "undo")
    graded, _ = tool(client, "adjust_color", {"whole_video": True, "brightness": 10})
    check(graded.get("whole_video") and graded["filters"][0]["id"] == "brightness",
          "adjust_color can grade the whole video")
    state, _ = tool(client, "get_state")
    check(state["undo"]["undo"].startswith(("AI: ", "IA: ")), "each color change is one step")
    for _ in range(3):
        tool(client, "undo")
    after, _ = tool(client, "get_timeline")
    check(after["tracks"] == before["tracks"], "undo returns the timeline to the start")


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--url", default=os.environ.get("SHOTCUT_AI_URL",
                                                        "http://127.0.0.1:9999/mcp"))
    parser.add_argument("--read-only", action="store_true")
    parser.add_argument("--media", help="A media file for the editing checks.")
    parser.add_argument("--bridge", help="Also check the stdio bridge at this path.")
    parser.add_argument("--python", help="The Python that runs the bridge (default: this one).")
    options = parser.parse_args()
    try:
        print("MCP over HTTP at %s" % options.url)
        client = HttpClient(options.url)
        handshake(client, "HTTP")
        read_only_checks(client, options.url)
        if not options.read_only:
            if not options.media:
                raise Failure("--media is needed for the editing checks (or use --read-only)")
            editing_checks(client, options.media)
            edit_plan_checks(client, options.media)
            review_checks(client, options.media)
            speed_color_checks(client, options.media)
        if options.bridge:
            print("MCP through the stdio bridge %s" % options.bridge)
            bridge = BridgeClient(options.bridge, options.url, options.python)
            try:
                handshake(bridge, "bridge")
                state, _ = tool(bridge, "get_state")
                check("project" in state, "bridge: get_state")
            finally:
                bridge.close()
    except (Failure, urllib.error.URLError, OSError) as error:
        print("FAILED: %s" % error)
        return 1
    print("All live MCP checks passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
