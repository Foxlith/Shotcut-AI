#!/usr/bin/env python3
"""Shotcut AI generators: an MCP server that makes material when a video lacks it.

Roadmap 5.5: each generator is a separate MCP server that can be replaced (for example by
one that calls a paid voice or music service). This one works offline and needs only the
Python standard library (Python 3.8 or later):

- voice_over: a voice-over WAV from a text, with the voices of the computer (Windows
  speech, macOS say, or espeak-ng on Linux). Shotcut's Notes > Text to Speech (Kokoro)
  sounds better but needs Docker.
- background_music: royalty-free background music (calm, upbeat or tense) of the length the
  video needs, synthesized here, with a fade in and out.
- list_voices and check_setup.

Files are written to the folder given (the project's folder is a good choice) and never
overwrite: a number is added to the name. Put them in the timeline with append_clip or an
EditPlan of the shotcut-ai server.

Client configuration (stdio):

    {"mcpServers": {"shotcut-generate": {"command": "python",
                                         "args": ["<path>/shotcut_generate.py"]}}}

Environment variables: SHOTCUT_TTS, a program used instead of the computer's voices that
takes espeak-ng's arguments (-v voice -s words-per-minute -w out.wav -f text.txt).
"""

import array
import json
import math
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import wave
from pathlib import Path

SERVER_NAME = "shotcut-generate"
SERVER_TITLE = "Shotcut AI generators"
VERSION = "1.0"
PROTOCOL_VERSIONS = ["2025-11-25", "2025-06-18", "2025-03-26", "2024-11-05"]
IS_WINDOWS = os.name == "nt"
IS_MAC = sys.platform == "darwin"
RATE = 22050

INSTRUCTIONS = (
    "Generators for Shotcut AI, for when the material lacks something: voice_over reads a "
    "text with a voice of this computer (list_voices; pick one of the user's language) and "
    "background_music makes royalty-free music of the length needed. Both write a WAV file "
    "in the folder given (use the project's folder) and never overwrite. Then put the file "
    "in the timeline with the shotcut-ai server (append_clip or an EditPlan), the music "
    "about 15 dB under the voice. Tell the user that the voice is the computer's and the "
    "music is simple: for a final video, their own recording or a licensed track is better.")


class ToolError(Exception):
    pass


# ---------------------------------------------------------------------------------------
# Files.

def output_folder(value):
    folder = Path(os.path.expanduser(str(value or "").strip()))
    if not str(value or "").strip() or not folder.is_absolute():
        raise ToolError("folder must be an absolute path (for example the project's folder).")
    folder.mkdir(parents=True, exist_ok=True)
    return folder


def free_name(folder, name, suffix):
    """folder/name.suffix, or name 2, name 3... when it exists: never overwrite."""
    safe = "".join(ch if ch.isalnum() or ch in " -_" else "_" for ch in name).strip() or "audio"
    path = folder / (safe + suffix)
    number = 2
    while path.exists():
        path = folder / ("%s %d%s" % (safe, number, suffix))
        number += 1
    return path


def wav_seconds(path):
    with wave.open(str(path), "rb") as audio:
        return round(audio.getnframes() / float(audio.getframerate()), 2)


# ---------------------------------------------------------------------------------------
# Voices of the computer.

POWERSHELL_VOICES = (
    "Add-Type -AssemblyName System.Speech; "
    "$s = New-Object System.Speech.Synthesis.SpeechSynthesizer; "
    "$s.GetInstalledVoices() | Where-Object { $_.Enabled } | ForEach-Object { "
    "$v = $_.VoiceInfo; '{0}|{1}|{2}' -f $v.Name, $v.Culture.Name, $v.Gender }")

# The text, voice, rate and file come in environment variables, never inside the script.
POWERSHELL_SPEAK = (
    "Add-Type -AssemblyName System.Speech; "
    "$s = New-Object System.Speech.Synthesis.SpeechSynthesizer; "
    "if ($env:SC_VOICE) { $s.SelectVoice($env:SC_VOICE) } "
    "elseif ($env:SC_LANGUAGE) { $v = $s.GetInstalledVoices() | Where-Object { $_.Enabled -and "
    "$_.VoiceInfo.Culture.Name.StartsWith($env:SC_LANGUAGE) } | Select-Object -First 1; "
    "if ($v) { $s.SelectVoice($v.VoiceInfo.Name) } }; "
    "$s.Rate = [int]$env:SC_RATE; "
    "$s.SetOutputToWaveFile($env:SC_OUTPUT); "
    "$s.Speak([IO.File]::ReadAllText($env:SC_TEXT, [Text.Encoding]::UTF8)); "
    "$s.Dispose()")


def engine():
    """(kind, program) of the voices available, or (None, None)."""
    override = os.environ.get("SHOTCUT_TTS")
    if override:
        return "espeak", override
    if IS_WINDOWS:
        program = shutil.which("powershell") or shutil.which("pwsh")
        return ("windows", program) if program else (None, None)
    if IS_MAC and shutil.which("say"):
        return "mac", shutil.which("say")
    for name in ("espeak-ng", "espeak"):
        if shutil.which(name):
            return "espeak", shutil.which(name)
    return None, None


def run(command, environment=None, timeout=300):
    try:
        done = subprocess.run(command, capture_output=True, text=True, timeout=timeout,
                              env=dict(os.environ, **(environment or {})),
                              creationflags=0x08000000 if IS_WINDOWS else 0)
    except (OSError, subprocess.TimeoutExpired) as error:
        raise ToolError("Could not run %s: %s" % (Path(command[0]).name, error))
    return done.returncode, done.stdout, done.stderr


def list_voices():
    kind, program = engine()
    voices = []
    if kind == "windows":
        code, out, err = run([program, "-NoProfile", "-NonInteractive", "-Command",
                              POWERSHELL_VOICES])
        for line in out.splitlines():
            parts = line.strip().split("|")
            if len(parts) == 3:
                voices.append({"name": parts[0], "language": parts[1], "gender": parts[2]})
    elif kind == "mac":
        code, out, err = run([program, "-v", "?"])
        for line in out.splitlines():
            name, _, rest = line.partition("  ")
            language = rest.strip().split(" ")[0] if rest.strip() else ""
            if name.strip():
                voices.append({"name": name.strip(), "language": language.replace("_", "-")})
    elif kind == "espeak":
        code, out, err = run([program, "--voices"])
        for line in out.splitlines()[1:]:
            parts = line.split()
            if len(parts) >= 4:
                voices.append({"name": parts[3], "language": parts[1]})
    return {"engine": kind, "voices": voices[:200]}


def voice_over(text, folder, name, voice, language, speed):
    text = str(text).strip()
    if not text:
        raise ToolError("text is empty.")
    kind, program = engine()
    if not kind:
        raise ToolError("This computer has no voices for text to speech: on Linux install "
                        "espeak-ng; on any system, Shotcut's Notes > Text to Speech (Kokoro, "
                        "with Docker) is another way.")
    target = free_name(output_folder(folder), name or "voice-over", ".wav")
    with tempfile.TemporaryDirectory(prefix="shotcut-voice-") as temporary:
        text_file = Path(temporary) / "text.txt"
        text_file.write_text(text, encoding="utf-8")
        if kind == "windows":
            # SAPI rates go from -10 to 10; 1.0 is 0.
            rate = max(-10, min(10, int(round((speed - 1.0) * 10))))
            code, out, err = run([program, "-NoProfile", "-NonInteractive", "-Command",
                                  POWERSHELL_SPEAK],
                                 {"SC_VOICE": voice or "", "SC_LANGUAGE": language or "",
                                  "SC_RATE": str(rate), "SC_OUTPUT": str(target),
                                  "SC_TEXT": str(text_file)})
        elif kind == "mac":
            command = [program, "-o", str(target), "--data-format=LEI16@22050", "-r",
                       str(int(175 * speed)), "-f", str(text_file)]
            if voice:
                command[1:1] = ["-v", voice]
            code, out, err = run(command)
        else:
            command = [program, "-s", str(int(165 * speed)), "-w", str(target),
                       "-f", str(text_file)]
            if voice or language:
                command[1:1] = ["-v", voice or language]
            code, out, err = run(command)
    if code != 0 or not target.is_file() or target.stat().st_size < 100:
        if target.exists():
            target.unlink()
        raise ToolError("The voice could not be made: %s" % (err or out).strip()[-300:])
    return {"file": str(target), "seconds": wav_seconds(target), "engine": kind,
            "voice": voice or language or "default",
            "next": "append_clip it on an audio track (shotcut-ai); "
                    "background_music for music under it"}


# ---------------------------------------------------------------------------------------
# Background music.

NOTES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}

# For each mood: tempo, the chords of a four-bar loop (root and its type), the sound of the
# pad, and whether there is a beat.
MOODS = {
    "calm": {"bpm": 72, "chords": [("C", "maj"), ("A", "min"), ("F", "maj"), ("G", "maj")],
             "beat": False, "pluck": False},
    "upbeat": {"bpm": 112, "chords": [("C", "maj"), ("G", "maj"), ("A", "min"), ("F", "maj")],
               "beat": True, "pluck": True},
    "tense": {"bpm": 90, "chords": [("A", "min"), ("F", "maj"), ("D", "min"), ("E", "maj")],
              "beat": True, "pluck": False},
}


def frequency(note, octave):
    return 440.0 * 2 ** ((NOTES[note] + 12 * (octave - 4) - 9) / 12.0)


def chord_frequencies(root, kind):
    base = frequency(root, 3)
    third = 3 if kind == "min" else 4
    return [base * 2 ** (step / 12.0) for step in (0, third, 7, 12)]


def render_loop(mood):
    """One loop of four bars as floats from -1 to 1."""
    style = MOODS[mood]
    beat = 60.0 / style["bpm"]
    bar = int(RATE * beat * 4)
    samples = [0.0] * (bar * 4)
    two_pi = 2.0 * math.pi
    for index, (root, kind) in enumerate(style["chords"]):
        start = index * bar
        notes = chord_frequencies(root, kind)
        for n in range(bar):
            t = n / RATE
            # A soft pad: each note with a slow swell and a little detune, like strings.
            envelope = min(1.0, t / 0.6) * min(1.0, (bar - n) / (RATE * 0.4))
            value = 0.0
            for f in notes:
                value += math.sin(two_pi * f * t) + 0.3 * math.sin(two_pi * f * 1.003 * t)
            samples[start + n] += 0.09 * envelope * value
            if style["pluck"]:
                # An arpeggio of eighth notes over the chord.
                step = int(t / (beat / 2))
                local = t - step * beat / 2
                f = notes[step % len(notes)] * 2
                samples[start + n] += 0.12 * math.exp(-local * 9) * math.sin(two_pi * f * local)
            if style["beat"]:
                position = t % beat
                # A kick on every beat and a soft hi-hat between.
                samples[start + n] += 0.5 * math.exp(-position * 25) * math.sin(
                    two_pi * (50 + 60 * math.exp(-position * 40)) * position)
                off = (t + beat / 2) % beat
                if off < 0.03:
                    noise = math.sin(n * 12.9898) * 43758.5453
                    samples[start + n] += 0.05 * (1 - off / 0.03) * (noise - math.floor(noise)
                                                                     - 0.5)
    return samples


def background_music(mood, seconds, folder, name):
    if mood not in MOODS:
        raise ToolError("mood: use %s." % ", ".join(MOODS))
    seconds = float(seconds)
    target = free_name(output_folder(folder), name or "music %s" % mood, ".wav")
    loop = render_loop(mood)
    total = int(seconds * RATE)
    fade = int(min(2.0, seconds / 4) * RATE)
    peak = max(1e-9, max(abs(v) for v in loop))
    data = array.array("h")
    for n in range(total):
        gain = min(1.0, n / max(1, fade), (total - n) / max(1, fade))
        data.append(int(max(-1.0, min(1.0, 0.7 * loop[n % len(loop)] / peak * gain)) * 32767))
    if sys.byteorder == "big":
        data.byteswap()
    with wave.open(str(target), "wb") as audio:
        audio.setnchannels(1)
        audio.setsampwidth(2)
        audio.setframerate(RATE)
        audio.writeframes(data.tobytes())
    return {"file": str(target), "seconds": wav_seconds(target), "mood": mood,
            "bpm": MOODS[mood]["bpm"],
            "next": "append_clip it on an audio track (shotcut-ai) with volume_db about -15 "
                    "under a voice; the beat every %.3f s helps to cut on it"
                    % (60.0 / MOODS[mood]["bpm"])}


# ---------------------------------------------------------------------------------------
# MCP.

def tool(name, title, description, properties, required=(), read_only=False):
    return {"name": name, "title": title, "description": description,
            "inputSchema": {"type": "object", "properties": properties,
                            "required": list(required), "additionalProperties": False},
            "annotations": {"title": title, "readOnlyHint": read_only, "openWorldHint": False,
                            "destructiveHint": False}}


FOLDER = {"type": "string",
          "description": "Absolute path of the folder for the file (the project's folder)."}
NAME = {"type": "string", "description": "File name without extension (a number is added "
                                         "when it exists)."}

TOOLS = [
    tool("check_setup", "Check setup",
         "Which voice engine this computer has and the moods of the music.", {},
         read_only=True),
    tool("list_voices", "List voices",
         "The voices of this computer for voice_over, with their language.", {},
         read_only=True),
    tool("voice_over", "Voice-over",
         "Reads a text aloud with a voice of this computer and writes a WAV file: a "
         "voice-over when there is no recording. Pick a voice of the user's language.",
         {"text": {"type": "string", "description": "What the voice says."},
          "folder": FOLDER, "name": NAME,
          "voice": {"type": "string", "description": "A name from list_voices."},
          "language": {"type": "string",
                       "description": "Instead of voice: a language such as es or en-US."},
          "speed": {"type": "number", "minimum": 0.5, "maximum": 2,
                    "description": "1 is normal (default)."}},
         ["text", "folder"]),
    tool("background_music", "Background music",
         "Makes royalty-free background music of the length needed (with a fade in and "
         "out) and writes a WAV file. Simple music for a draft or when there is none.",
         {"mood": {"type": "string", "enum": sorted(MOODS),
                   "description": "calm (soft chords), upbeat (beat and arpeggio) or tense."},
          "seconds": {"type": "number", "minimum": 2, "maximum": 600},
          "folder": FOLDER, "name": NAME},
         ["mood", "seconds", "folder"]),
]
TOOLS_BY_NAME = {entry["name"]: entry for entry in TOOLS}


def validate(schema, arguments):
    for key in schema.get("required", []):
        if key not in arguments:
            return "Missing argument \"%s\"." % key
    for key, value in arguments.items():
        spec = schema["properties"].get(key)
        if spec is None:
            return "Unknown argument \"%s\"; use %s." % (key, ", ".join(schema["properties"]))
        kind = spec.get("type")
        if kind == "string" and not isinstance(value, str):
            return "\"%s\" must be a string." % key
        if kind == "number":
            if isinstance(value, bool) or not isinstance(value, (int, float)):
                return "\"%s\" must be a number." % key
            if value < spec.get("minimum", -1e18) or value > spec.get("maximum", 1e18):
                return "\"%s\" must be from %s to %s." % (key, spec.get("minimum"),
                                                          spec.get("maximum"))
        if "enum" in spec and value not in spec["enum"]:
            return "\"%s\" must be one of %s." % (key, ", ".join(spec["enum"]))
    return None


def call_tool(name, arguments):
    entry = TOOLS_BY_NAME.get(name)
    if not entry:
        raise KeyError(name)
    error = validate(entry["inputSchema"], arguments)
    if error:
        return error, True
    try:
        if name == "check_setup":
            kind, program = engine()
            data = {"voice_engine": kind, "program": program, "moods": sorted(MOODS),
                    "python": sys.version.split()[0]}
        elif name == "list_voices":
            data = list_voices()
        elif name == "voice_over":
            data = voice_over(arguments["text"], arguments["folder"], arguments.get("name"),
                              arguments.get("voice"), arguments.get("language"),
                              arguments.get("speed", 1.0))
        else:
            data = background_music(arguments["mood"], arguments["seconds"],
                                    arguments["folder"], arguments.get("name"))
    except ToolError as error:
        return str(error), True
    return json.dumps(data, ensure_ascii=False, separators=(",", ":")), False


class Server:
    def __init__(self, output=None):
        self.output = output or sys.stdout
        self.lock = threading.Lock()

    def reply(self, request_id, result=None, error=None):
        message = {"jsonrpc": "2.0", "id": request_id}
        if error:
            message["error"] = error
        else:
            message["result"] = result
        with self.lock:
            self.output.write(json.dumps(message, ensure_ascii=False) + "\n")
            self.output.flush()

    def handle(self, message):
        if not isinstance(message, dict) or message.get("jsonrpc") != "2.0":
            self.reply(message.get("id") if isinstance(message, dict) else None,
                       error={"code": -32600, "message": "Invalid request"})
            return
        method, request_id = message.get("method"), message.get("id")
        params = message.get("params") or {}
        if method is None or request_id is None:
            return
        if method == "initialize":
            requested = params.get("protocolVersion")
            self.reply(request_id, {
                "protocolVersion": requested if requested in PROTOCOL_VERSIONS
                else PROTOCOL_VERSIONS[0],
                "capabilities": {"tools": {"listChanged": False}},
                "serverInfo": {"name": SERVER_NAME, "title": SERVER_TITLE, "version": VERSION},
                "instructions": INSTRUCTIONS})
        elif method in ("ping", "logging/setLevel"):
            self.reply(request_id, {})
        elif method == "tools/list":
            self.reply(request_id, {"tools": TOOLS})
        elif method in ("resources/list", "resources/templates/list", "prompts/list"):
            key = {"resources/list": "resources", "resources/templates/list":
                   "resourceTemplates", "prompts/list": "prompts"}[method]
            self.reply(request_id, {key: []})
        elif method == "tools/call":
            threading.Thread(target=self.tools_call, args=(request_id, params),
                             daemon=True).start()
        else:
            self.reply(request_id, error={"code": -32601,
                                          "message": "Method not found: %s" % method})

    def tools_call(self, request_id, params):
        try:
            text, is_error = call_tool(params.get("name"), params.get("arguments") or {})
        except KeyError:
            self.reply(request_id, error={"code": -32602,
                                          "message": "Unknown tool: %s" % params.get("name")})
            return
        except Exception as error:  # Never leave a request without an answer.
            text, is_error = "Internal error: %s" % error, True
        self.reply(request_id, {"content": [{"type": "text", "text": text}],
                                "isError": is_error})

    def run(self, stream=None):
        for line in stream or sys.stdin:
            line = line.strip()
            if not line:
                continue
            try:
                message = json.loads(line)
            except ValueError:
                self.reply(None, error={"code": -32700, "message": "Parse error"})
                continue
            for item in message if isinstance(message, list) else [message]:
                self.handle(item)


def main():
    if hasattr(sys.stdin, "reconfigure"):
        sys.stdin.reconfigure(encoding="utf-8")
        sys.stdout.reconfigure(encoding="utf-8", newline="\n")
    Server().run()


if __name__ == "__main__":
    main()
