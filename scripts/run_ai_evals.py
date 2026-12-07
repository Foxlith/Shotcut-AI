#!/usr/bin/env python3
"""
run_ai_evals.py

Evals of the AI itself (Stage 6 of docs/analisis-y-rutas-2026-12.md): Claude gets each
request of ai/evals/*.json in plain words, edits a running Shotcut AI through its MCP tools
like it would for a user, and the result is checked with the same checks as the reference
plans (scripts/run_edit_plan_evals.py). It reports, per task, whether it passed, the tool
calls, the undo steps, the tokens and the time, and puts the timeline back.

    pip install anthropic
    ant auth login            # or set ANTHROPIC_API_KEY
    python scripts/run_edit_plan_evals.py --make-media /tmp/evals-media --mode plan
    python scripts/run_ai_evals.py --media-dir /tmp/evals-media
    python scripts/run_ai_evals.py --media-dir DIR --without-plan   # no apply_edit_plan

--without-plan hides apply_edit_plan, so that the same model edits clip by clip: comparing
both runs answers whether the EditPlan edits better (task 4.5). The instructions are the
Skill editor-video (ai/plugin/skills/editor-video). Each run spends tokens on the Claude API.

Other AIs (roadmap 6.4: the system must not depend on one model): --provider openai talks
to any API compatible with OpenAI's chat completions, with the same tasks, tools and checks
and only the Python standard library:

    python scripts/run_ai_evals.py --media-dir DIR --provider openai --model gpt-5
    python scripts/run_ai_evals.py --media-dir DIR --provider openai --model gemini-2.5-pro \
        --base-url https://generativelanguage.googleapis.com/v1beta/openai --api-key-env GEMINI_API_KEY
    python scripts/run_ai_evals.py --media-dir DIR --provider openai --model local \
        --base-url http://127.0.0.1:8080/v1 --api-key-env ""      # llama.cpp server

Pictures that tools return (render_preview) are only described to these models in words.
"""

import argparse
import glob
import importlib.util
import json
import os
import re
import sys
import time
import urllib.error
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SKILL = os.path.join(ROOT, "ai", "plugin", "skills", "editor-video", "SKILL.md")
MAX_TURNS = 40


def load_reference_runner():
    """The MCP client, checks and reset of run_edit_plan_evals.py."""
    spec = importlib.util.spec_from_file_location(
        "run_edit_plan_evals", os.path.join(ROOT, "scripts", "run_edit_plan_evals.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def instructions(server_instructions):
    """The Skill without its front matter, after the server's own instructions."""
    with open(SKILL, encoding="utf-8") as skill:
        text = re.sub(r"^---.*?---\s*", "", skill.read(), flags=re.S)
    return (server_instructions + "\n\n" + text + "\n\nThis is an automated test: do the "
            "request without asking for confirmation, then say in one line what you did.")


def tool_definitions(client, without_plan):
    tools = []
    for tool in client.request("tools/list")["tools"]:
        if without_plan and tool["name"] == "apply_edit_plan":
            continue
        tools.append({"name": tool["name"], "description": tool.get("description", ""),
                      "input_schema": tool["inputSchema"],
                      # Inputs stream as they are written; the server checks them.
                      "eager_input_streaming": True})
    return tools


def mcp_result(client, name, arguments):
    """Runs an MCP tool and gives the content blocks of a tool_result."""
    result = client.request("tools/call", {"name": name, "arguments": arguments})
    content = []
    for block in result.get("content", []):
        if block["type"] == "text":
            content.append({"type": "text", "text": block["text"]})
        elif block["type"] == "image":
            content.append({"type": "image", "source": {
                "type": "base64", "media_type": block.get("mimeType", "image/jpeg"),
                "data": block["data"]}})
    return content or [{"type": "text", "text": "(no output)"}], bool(result.get("isError"))


def run_task(anthropic_client, model, mcp, task, names, system, tools):
    files = ", ".join(sorted(os.path.basename(path) for path in glob.glob(
        os.path.join(names["media"], "*")) if not path.endswith(".json")))
    request = ("%s\n\nThe files are in %s: %s. Save exports in %s."
               % (task["request"], names["media"], files, names["out"]))
    messages = [{"role": "user", "content": request}]
    calls, used, tokens = 0, set(), {"input": 0, "output": 0, "cache_read": 0}
    begun = time.monotonic()
    for _ in range(MAX_TURNS):
        with anthropic_client.messages.stream(
                model=model, max_tokens=16000,
                system=[{"type": "text", "text": system,
                         "cache_control": {"type": "ephemeral"}}],
                cache_control={"type": "ephemeral"},
                tools=tools, messages=messages) as stream:
            response = stream.get_final_message()
        tokens["input"] += response.usage.input_tokens
        tokens["output"] += response.usage.output_tokens
        tokens["cache_read"] += getattr(response.usage, "cache_read_input_tokens", 0) or 0
        if response.stop_reason in ("refusal", "max_tokens"):
            # A cut or refused turn may hold a truncated tool call: never run it.
            return calls, used, tokens, time.monotonic() - begun, "stopped: " + response.stop_reason
        tool_uses = [block for block in response.content if block.type == "tool_use"]
        messages.append({"role": "assistant", "content": response.content})
        if not tool_uses:
            text = "".join(block.text for block in response.content if block.type == "text")
            return calls, used, tokens, time.monotonic() - begun, text.strip()[:300]
        results = []
        for block in tool_uses:
            calls += 1
            used.add(block.name)
            content, is_error = mcp_result(mcp, block.name, block.input)
            results.append({"type": "tool_result", "tool_use_id": block.id,
                            "content": content, "is_error": is_error})
        messages.append({"role": "user", "content": results})
    return calls, used, tokens, time.monotonic() - begun, "stopped: too many turns"


def openai_tools(tools):
    """The same tools in the format of OpenAI's chat completions."""
    return [{"type": "function", "function": {"name": tool["name"],
                                              "description": tool["description"],
                                              "parameters": tool["input_schema"]}}
            for tool in tools]


def openai_chat(base_url, api_key, body):
    request = urllib.request.Request(
        base_url.rstrip("/") + "/chat/completions", data=json.dumps(body).encode("utf-8"),
        method="POST", headers=dict({"Content-Type": "application/json"},
                                    **({"Authorization": "Bearer " + api_key} if api_key else {})))
    try:
        with urllib.request.urlopen(request, timeout=600) as response:
            return json.loads(response.read().decode("utf-8"))
    except urllib.error.HTTPError as error:
        raise OSError("the API answered %d: %s" % (error.code,
                                                   error.read().decode("utf-8", "replace")[:300]))


def run_task_openai(base_url, api_key, model, mcp, task, names, system, tools):
    """run_task for an API compatible with OpenAI's chat completions."""
    files = ", ".join(sorted(os.path.basename(path) for path in glob.glob(
        os.path.join(names["media"], "*")) if not path.endswith(".json")))
    request = ("%s\n\nThe files are in %s: %s. Save exports in %s."
               % (task["request"], names["media"], files, names["out"]))
    messages = [{"role": "system", "content": system}, {"role": "user", "content": request}]
    calls, used, tokens = 0, set(), {"input": 0, "output": 0, "cache_read": 0}
    begun = time.monotonic()
    for _ in range(MAX_TURNS):
        response = openai_chat(base_url, api_key, {"model": model, "messages": messages,
                                                   "tools": tools, "tool_choice": "auto"})
        usage = response.get("usage") or {}
        tokens["input"] += usage.get("prompt_tokens", 0)
        tokens["output"] += usage.get("completion_tokens", 0)
        tokens["cache_read"] += (usage.get("prompt_tokens_details") or {}).get("cached_tokens", 0)
        choice = response["choices"][0]
        message = choice["message"]
        if choice.get("finish_reason") in ("length", "content_filter"):
            # A cut turn may hold a truncated tool call: never run it.
            return calls, used, tokens, time.monotonic() - begun, \
                "stopped: " + choice["finish_reason"]
        tool_calls = message.get("tool_calls") or []
        messages.append({"role": "assistant", "content": message.get("content") or "",
                         **({"tool_calls": tool_calls} if tool_calls else {})})
        if not tool_calls:
            return calls, used, tokens, time.monotonic() - begun, \
                (message.get("content") or "").strip()[:300]
        for call in tool_calls:
            calls += 1
            name = call["function"]["name"]
            used.add(name)
            try:
                arguments = json.loads(call["function"].get("arguments") or "{}")
                if not isinstance(arguments, dict):
                    raise ValueError("not an object")
            except ValueError as error:
                text = "INVALID_JSON: the arguments are not a JSON object (%s)" % error
            else:
                content, is_error = mcp_result(mcp, name, arguments)
                text = "\n".join(block["text"] if block["type"] == "text"
                                 else "(a picture, which this test does not send)"
                                 for block in content)
                if is_error:
                    text = "Error: " + text
            messages.append({"role": "tool", "tool_call_id": call["id"], "content": text})
    return calls, used, tokens, time.monotonic() - begun, "stopped: too many turns"


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--url", default=os.environ.get("SHOTCUT_AI_URL",
                                                        "http://127.0.0.1:9999/mcp"))
    parser.add_argument("--evals", default=os.path.join(ROOT, "ai", "evals"))
    parser.add_argument("--media-dir", required=True,
                        help="Folder with the test media, as Shotcut AI sees it "
                             "(run_edit_plan_evals.py --make-media makes it).")
    parser.add_argument("--out-dir", help="Where exports go (default: the media folder).")
    parser.add_argument("--model", default="claude-opus-5-5")
    parser.add_argument("--task", help="Only this task (its id).")
    parser.add_argument("--without-plan", action="store_true",
                        help="Hide apply_edit_plan: the model edits clip by clip.")
    parser.add_argument("--report", help="Write the results as JSON here.")
    parser.add_argument("--provider", choices=["anthropic", "openai"], default="anthropic",
                        help="anthropic (Claude, the default) or openai: any API compatible "
                             "with OpenAI's chat completions.")
    parser.add_argument("--base-url", default="https://api.openai.com/v1",
                        help="With --provider openai: the API's address.")
    parser.add_argument("--api-key-env", default="OPENAI_API_KEY",
                        help="With --provider openai: the environment variable with the key "
                             "(empty for a local server without one).")
    options = parser.parse_args()

    if options.provider == "anthropic":
        try:
            import anthropic
        except ImportError:
            print("This script needs the Anthropic SDK: pip install anthropic")
            return 2
    elif options.model.startswith("claude-"):
        print("--provider openai needs --model: the model of that API.")
        return 2
    reference = load_reference_runner()
    media = os.path.abspath(options.media_dir)
    names = {"media": media, "out": os.path.abspath(options.out_dir or media)}
    tasks = [json.load(open(path, encoding="utf-8"))
             for path in sorted(glob.glob(os.path.join(options.evals, "*.json")))]
    if options.task:
        tasks = [task for task in tasks if task["id"] == options.task]

    mcp = reference.Client(options.url)
    claude = anthropic.Anthropic() if options.provider == "anthropic" else None
    api_key = os.environ.get(options.api_key_env, "") if options.api_key_env else ""
    results = []
    try:
        initialized = mcp.request("initialize", {
            "protocolVersion": "2025-06-18", "capabilities": {},
            "clientInfo": {"name": "ai-evals", "version": "1"}})
        system = instructions(initialized.get("instructions", ""))
        tools = tool_definitions(mcp, options.without_plan)
        start = mcp.tool("get_timeline", count=False)["tracks"]
        if any(clip for track in start for clip in track["clips"]):
            raise reference.Failure("the timeline has clips: start from a new project")
        for task in tasks:
            if claude:
                calls, used, tokens, seconds, answer = run_task(
                    claude, options.model, mcp, task, names, system, tools)
            else:
                calls, used, tokens, seconds, answer = run_task_openai(
                    options.base_url, api_key, options.model, mcp, task, names, system,
                    openai_tools(tools))
            plan = mcp.tool("export_edit_plan", count=False)["plan"]
            timeline = mcp.tool("get_timeline", count=False)
            problems = [message for message in (reference.check(item, plan, timeline, mcp)
                                                for item in task["checks"]) if message]
            steps = reference.reset(mcp, start)
            result = {"task": task["id"], "passed": not problems, "problems": problems,
                      "calls": calls, "undo_steps": steps, "seconds": round(seconds, 1),
                      "tokens": tokens, "used_plan": "apply_edit_plan" in used,
                      "tools": sorted(used), "answer": answer}
            results.append(result)
            print("%-4s %-24s %2d calls %2d steps %6.1f s %7d tokens in%s  %s"
                  % ("ok" if result["passed"] else "FAIL", task["id"], calls, steps, seconds,
                     tokens["input"] + tokens["cache_read"],
                     " (plan)" if result["used_plan"] else "", "; ".join(problems)))
    except (reference.Failure, OSError) as error:
        print("FAILED: %s" % error)
        return 1

    passed = sum(result["passed"] for result in results)
    print("%s%s: %d/%d passed, %d tool calls, %d undo steps, %.0f s"
          % (options.model, " without apply_edit_plan" if options.without_plan else "",
             passed, len(results), sum(r["calls"] for r in results),
             sum(r["undo_steps"] for r in results), sum(r["seconds"] for r in results)))
    if options.report:
        with open(options.report, "w", encoding="utf-8") as report:
            json.dump(results, report, indent=1, ensure_ascii=False)
    return 0 if passed == len(results) else 1


if __name__ == "__main__":
    sys.exit(main())
