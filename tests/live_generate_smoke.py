#!/usr/bin/env python3
"""
Live check of the generators of Shotcut AI (scripts/shotcut_generate.py, roadmap 5.5): the
MCP handshake, background music of the right length that never overwrites, and a
voice-over with the voices of this computer.

    python tests/live_generate_smoke.py --server scripts/shotcut_generate.py
    python tests/live_generate_smoke.py --server <app>/share/shotcut/mcp/shotcut_generate.py \
        --python <app>/python/python.exe --require-voice

--fake-voice uses tests/media/fake_tts.py where the computer has no voices (Linux CI);
--require-voice fails when the computer has none (Windows has its own).
Exit code 0 means every check passed.
"""

import argparse
import json
import os
import subprocess
import sys
import tempfile
import wave

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOLS = {"check_setup", "list_voices", "voice_over", "background_music"}


class Failure(Exception):
    pass


def check(condition, message):
    if not condition:
        raise Failure(message)
    print("  ok  " + message)


class Server:
    def __init__(self, command, environment):
        self.process = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                        env=environment, text=True, encoding="utf-8")
        self.count = 0

    def request(self, method, params=None):
        self.count += 1
        self.process.stdin.write(json.dumps({"jsonrpc": "2.0", "id": self.count,
                                             "method": method, "params": params or {}}) + "\n")
        self.process.stdin.flush()
        while True:
            line = self.process.stdout.readline()
            if not line:
                raise Failure("the server stopped")
            message = json.loads(line)
            if message.get("id") == self.count:
                if "error" in message:
                    raise Failure("%s: %s" % (method, message["error"]))
                return message["result"]

    def tool(self, name, arguments, expect_error=False):
        result = self.request("tools/call", {"name": name, "arguments": arguments})
        text = result["content"][0]["text"]
        if result.get("isError") != expect_error:
            raise Failure("%s(%s): %s" % (name, json.dumps(arguments), text))
        return text if expect_error else json.loads(text)

    def close(self):
        self.process.stdin.close()
        self.process.wait(10)


def seconds(path):
    with wave.open(path, "rb") as audio:
        return audio.getnframes() / float(audio.getframerate())


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--server", default=os.path.join(ROOT, "scripts", "shotcut_generate.py"))
    parser.add_argument("--python", default=sys.executable)
    parser.add_argument("--fake-voice", action="store_true")
    parser.add_argument("--require-voice", action="store_true")
    options = parser.parse_args()
    environment = dict(os.environ)
    if options.fake_voice:
        environment["SHOTCUT_TTS"] = os.path.join(ROOT, "tests", "media", "fake_tts.py")
    server = Server([options.python, options.server], environment)
    try:
        init = server.request("initialize", {"protocolVersion": "2025-06-18", "capabilities": {},
                                             "clientInfo": {"name": "smoke", "version": "1"}})
        check(init["serverInfo"]["name"] == "shotcut-generate", "server is shotcut-generate")
        names = {tool["name"] for tool in server.request("tools/list")["tools"]}
        check(names == TOOLS, "tools/list has the %d tools" % len(TOOLS))
        setup = server.tool("check_setup", {})
        print("      voice engine: %s" % setup["voice_engine"])
        with tempfile.TemporaryDirectory(prefix="shotcut-generate-") as folder:
            music = server.tool("background_music", {"mood": "upbeat", "seconds": 12,
                                                     "folder": folder})
            check(abs(seconds(music["file"]) - 12) < 0.05 and music["bpm"] == 112,
                  "background_music: 12 s upbeat at 112 BPM")
            again = server.tool("background_music", {"mood": "upbeat", "seconds": 3,
                                                     "folder": folder})
            check(again["file"] != music["file"] and os.path.isfile(music["file"]),
                  "background_music never overwrites (%s)" % os.path.basename(again["file"]))
            error = server.tool("background_music", {"mood": "sad", "seconds": 3,
                                                     "folder": folder}, expect_error=True)
            check("calm" in error, "a wrong mood is a tool error that lists the moods")
            if not setup["voice_engine"]:
                if options.require_voice:
                    raise Failure("this computer has no voices")
                print("  --  voice_over not checked (no voices; use --fake-voice)")
            else:
                voices = server.tool("list_voices", {})
                print("      %d voice(s): %s" % (len(voices["voices"]), ", ".join(
                    "%s (%s)" % (v["name"], v["language"]) for v in voices["voices"][:4])))
                spoken = server.tool("voice_over", {
                    "text": "Hello, this is the voice-over of Shotcut AI. It is made on this "
                            "computer, without the internet.",
                    "folder": folder, "language": "en"})
                check(seconds(spoken["file"]) > 2.0,
                      "voice_over: %.1f s with %s" % (seconds(spoken["file"]), spoken["engine"]))
    except (Failure, OSError, ValueError) as error:
        print("FAILED: %s" % error)
        return 1
    finally:
        server.close()
    print("All generator checks passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
