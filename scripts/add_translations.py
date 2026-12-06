#!/usr/bin/env python3
"""
add_translations.py

Adds new messages to a Qt .ts file without touching the others (no lupdate run over the
whole file, so the diff stays small):

    python scripts/add_translations.py translations/shotcut_es.ts entries.json

entries.json is a list of [context, source, translation]. Source and translation are
plain text; they are escaped for XML here. A message that the context already has is
left as it is. Only the Python standard library is needed.
"""

import json
import re
import sys
from xml.sax.saxutils import escape


def add(ts_path, entries):
    text = open(ts_path, encoding="utf-8").read()
    added = 0
    for context, source, translation in entries:
        source_xml = escape(source, {'"': "&quot;", "'": "&apos;"})
        message = ("    <message>\n        <source>%s</source>\n"
                   "        <translation>%s</translation>\n    </message>\n"
                   % (source_xml, escape(translation, {'"': "&quot;", "'": "&apos;"})))
        match = re.search(r"(<context>\s*<name>%s</name>.*?)(</context>)" % re.escape(context),
                          text, re.S)
        if match:
            if "<source>%s</source>" % source_xml in match.group(1):
                continue
            text = text[:match.end(1)] + message + text[match.end(1):]
        else:
            end = text.rindex("</TS>")
            text = (text[:end] + "<context>\n    <name>%s</name>\n%s</context>\n" % (context, message)
                    + text[end:])
        added += 1
    open(ts_path, "w", encoding="utf-8").write(text)
    return added


if __name__ == "__main__":
    print("added", add(sys.argv[1], json.load(open(sys.argv[2], encoding="utf-8"))))
