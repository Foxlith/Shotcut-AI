#!/usr/bin/env python3
"""A stand-in for espeak-ng in the tests (SHOTCUT_TTS): it takes espeak-ng's arguments
(-v voice -s words-per-minute -w out.wav -f text.txt) and writes a tone of about the time
the text takes to say, so that voice_over can be tested where no voice is installed."""

import array
import math
import sys
import wave


def main(arguments):
    if "--voices" in arguments:
        print("Pty Language       Age/Gender VoiceName          File          Other Languages")
        print(" 5  es              --/M      Spanish            roa/es")
        print(" 5  en-us           --/M      English_(America)  gmw/en-US")
        return 0
    output = arguments[arguments.index("-w") + 1]
    with open(arguments[arguments.index("-f") + 1], encoding="utf-8") as text_file:
        words = len(text_file.read().split())
    speed = int(arguments[arguments.index("-s") + 1]) if "-s" in arguments else 165
    seconds = max(0.5, words * 60.0 / speed)
    rate = 22050
    data = array.array("h", (int(6000 * math.sin(2 * math.pi * 180 * n / rate))
                             for n in range(int(rate * seconds))))
    with wave.open(output, "wb") as audio:
        audio.setnchannels(1)
        audio.setsampwidth(2)
        audio.setframerate(rate)
        audio.writeframes(data.tobytes())
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
