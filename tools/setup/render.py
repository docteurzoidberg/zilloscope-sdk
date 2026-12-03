#!/usr/bin/env python3
"""Writes the files of /setup from the profile: the skills this user can use (.claude/skills/<skill>/SKILL.md) and
the managed block of CLAUDE.local.md, from the templates of .claude/setup/templates/. The same profile always gives
the same files. Standard library only: it runs before ESPHome is installed.

    tools/setup/render.py [--profile FILE] [--out DIR] [--dry-run] [--force]
    tools/setup/render.py --check [--mcp NAME,NAME...]    /setup check

--dry-run: shows the diff of every file, writes nothing. --check: surveys this machine again (in memory) and says
what /setup would change with the profile's answers, writing nothing; exit code 1 when something would. --out:
another root to write into (default: the repository). --force: also replaces a file edited by hand, or one /setup
did not write; only with the user's agreement.

The profile (.claude/setup/profile.json, out of git):

    {"version": 1,
     "survey": {...tools/setup/survey.py...},
     "answers": {"date": "2026-11-29", "language": "French", "projects": [...], "devices": [...],
                 "ha": {"kind": "supervised" | "core" | "none", "changes": "request" | "tasks"},
                 "mdns": "ask" | "allowed", "notes": [lines]},
     "outputs": {path: {"sha256", "template"}}}      written here: what each file was when it was written

The facts of .env (Home Assistant's address, the copy method, the token, the build tools' mode) come from the
survey, never from the answers.

A template is text with values and blocks (no loops), read by render():

    {{ha.url}}                       a value of the context (context()); a value that is None is an error
    <!-- if ha.copy == "smb" -->     a block kept when its condition is true; then elif, else, end
    <!-- if docker and not mdns.possible -->

A condition: terms joined by "and" and "or" ("and" first, no parentheses); a term is KEY (true when the value is),
not TERM, KEY == "text" or KEY != "text". A key that is not in the context is an error, in a value or in a
condition, so that a typing error never passes silently. A directive alone on its line takes the line with it.
Each template's manifest.json gives what its skill requires: {"requires": {condition: why it is missing}}.
"""
import argparse
import difflib
import hashlib
import json
import os
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import zstool  # noqa: E402
from zstool import ROOT  # noqa: E402

TEMPLATES = ROOT / ".claude" / "setup" / "templates"
PROFILE = ROOT / ".claude" / "setup" / "profile.json"
BEGIN, END = "<!-- zilloscope-setup:begin -->", "<!-- zilloscope-setup:end -->"
DIRECTIVE = re.compile(r"<!-- (if|elif|else|end)(?: ([^<>]*?))? -->")
VALUE = re.compile(r"\{\{\s*([\w.]+)\s*\}\}")
KEY = r"[A-Za-z_][\w.]*"


class TemplateError(Exception):
    pass


# ---- the template engine


def evaluate(condition: str, context: dict, where: str = "") -> bool:
    def value(key):
        if key not in context:
            raise TemplateError(f"{where}unknown key {key!r} in <!-- if {condition} -->")
        return context[key]

    def term(text):
        text = text.strip()
        if text.startswith("not "):
            return not term(text[4:])
        match = re.fullmatch(rf'({KEY})\s*(==|!=)\s*"([^"]*)"', text)
        if match:
            key, operator, expected = match.groups()
            equal = str(value(key)) == expected
            return equal if operator == "==" else not equal
        if re.fullmatch(KEY, text):
            return bool(value(text))
        raise TemplateError(f"{where}cannot read the condition term {text!r}")

    return any(all(term(part) for part in alternative.split(" and ")) for alternative in condition.split(" or "))


def substitute(text: str, context: dict, where: str = "") -> str:
    def value(match):
        key = match.group(1)
        if key not in context:
            raise TemplateError(f"{where}unknown key {{{{{key}}}}}")
        if context[key] is None:
            raise TemplateError(f"{where}{{{{{key}}}}} has no value here: guard it with a block")
        return str(context[key])

    return VALUE.sub(value, text)


def render(text: str, context: dict, name: str = "template") -> str:
    """The template's text with its blocks resolved and its values replaced."""
    out, stack, position = [], [], 0  # stack: [taken, on] per open block; taken is None after else

    def line(offset):
        return f"{name}:{text.count(chr(10), 0, offset) + 1}: "

    for match in DIRECTIVE.finditer(text):
        start, end = match.start(), match.end()
        line_start = text.rfind("\n", 0, start) + 1
        line_end = text.find("\n", end)
        line_end = len(text) if line_end < 0 else line_end
        if not text[line_start:start].strip() and not text[end:line_end].strip():  # alone on its line: takes it
            start, end = line_start, min(line_end + 1, len(text))
        if all(on for _, on in stack):
            out.append(substitute(text[position:start], context, line(position)))
        position = end
        kind, condition = match.group(1), match.group(2)
        where = line(match.start())
        if kind == "if":
            if not condition:
                raise TemplateError(f"{where}<!-- if --> without a condition")
            result = evaluate(condition, context, where)
            stack.append([result, result])
            continue
        if not stack:
            raise TemplateError(f"{where}<!-- {kind} --> without <!-- if -->")
        block = stack[-1]
        if kind == "elif":
            if block[0] is None:
                raise TemplateError(f"{where}<!-- elif --> after <!-- else -->")
            result = evaluate(condition or "", context, where)
            block[1] = not block[0] and result
            block[0] = block[0] or result
        elif kind == "else":
            if block[0] is None:
                raise TemplateError(f"{where}two <!-- else --> in one block")
            block[1], block[0] = not block[0], None
        else:
            stack.pop()
    if stack:
        raise TemplateError(f"{name}: {len(stack)} block(s) without <!-- end -->")
    out.append(substitute(text[position:], context, line(position)))
    return "".join(out)


# ---- the profile and the context


def _choice(value, allowed, what):
    if value not in allowed:
        raise SystemExit(f"profile: {what} is {value!r}, expected one of {', '.join(allowed)}")
    return value


def _bullets(lines) -> str:
    lines = list(lines)
    return "\n".join(f"  - {line}" for line in lines) if lines else "  - none"


def context(profile: dict) -> dict:
    """The values and conditions the templates use, from the profile."""
    try:
        survey, answers = profile["survey"], profile["answers"]
    except KeyError as missing:
        raise SystemExit(f"profile: no {missing.args[0]} (tools/setup/survey.py --save, then /setup's answers)")
    doctor = survey["doctor"]
    platform = doctor["platform"]
    toolchain = doctor["toolchain"]
    docker = toolchain["mode"] == "docker"
    tools = {name: bool(tool["found"]) for name, tool in doctor["tools"].items()}
    mcp = survey["mcp"]
    servers = mcp.get("servers") or []
    ha_answers = answers.get("ha", {})
    kind = _choice(ha_answers.get("kind", survey["ha"]["kind"]), ("supervised", "core", "none"),
                   "answers.ha.kind")
    if survey["ha"]["kind"] and kind != "none" and kind != survey["ha"]["kind"]:
        raise SystemExit(f"profile: answers.ha.kind is {kind}, but Home Assistant says {survey['ha']['kind']}")
    has_ha = kind != "none"
    host = doctor["ha"]["host"] if has_ha else None

    def server(*words):
        return next((name for name in servers if any(word in name.lower() for word in words)), None)

    browser = server("chrome") or server("firefox")
    values = {
        "date": answers["date"],
        "language": answers["language"],
        "python": survey["python"],
        "os": platform["os"],
        "os.label": {"linux": "Linux", "windows": "Windows", "macos": "macOS"}[platform["os"]]
                    + (" (WSL)" if platform["wsl"] else ""),
        "wsl": platform["wsl"],
        "windows": platform["os"] == "windows",
        "toolchain": toolchain["mode"],
        "docker": docker,
        "docker.desktop": bool(toolchain["docker"]["desktop"]),
        "mdns.possible": not docker or bool(toolchain["docker"]["host_network"]),
        "mdns": _choice(answers.get("mdns", "ask"), ("ask", "allowed"), "answers.mdns"),
        "paths.root": survey["paths"]["root"],
        "paths.cache": survey["paths"]["cache"],
        "paths.tools_python": survey["paths"]["tools_python"] if not docker else None,
        "projects": ", ".join(f"`{name}`" for name in answers.get("projects", [])) or "none yet",
        "devices": ", ".join(f"`{name}`" for name in answers.get("devices", [])) or "none (simulators only)",
        "notes": _bullets(answers.get("notes", [])),
        "ha": has_ha,
        "ha.kind": kind,
        "ha.kind.label": {"supervised": "HA OS or Supervised", "core": "Container or Core", "none": "none"}[kind],
        "ha.supervisor": kind == "supervised",
        "ha.host": host,
        "ha.url": (doctor["ha"].get("url") or f"http://{host}:{doctor['ha']['port']}") if has_ha else None,
        "ha.copy": doctor["ha"]["copy"] if has_ha else None,
        "ha.token": has_ha and survey["ha"]["token"],
        "ha.changes": _choice(ha_answers.get("changes", "request"), ("request", "tasks"), "answers.ha.changes")
                      if has_ha else None,
        "pc_host": survey["env"]["pc_host"],
        "mcp.home_assistant": has_ha and bool(mcp.get("home_assistant")),
        "mcp.home_assistant.server": server("home-assistant", "home_assistant", "homeassistant", "hass"),
        "mcp.browser": bool(browser),
        "mcp.browser.server": browser,
        "mcp.browser.chrome": bool(browser and "chrome" in browser.lower()),
    }
    for name, found in tools.items():
        values[f"tools.{name.replace('-', '_')}"] = found
    return values


# ---- the files


def digest(text: str) -> str:
    return hashlib.sha256(text.encode("utf-8")).hexdigest()


def skills(values: dict) -> tuple:
    """The skills to produce, {name: template}, and the others, {name: [why]}."""
    produced, excluded = {}, {}
    for folder in sorted(path for path in TEMPLATES.iterdir() if (path / "manifest.json").is_file()):
        manifest = json.loads((folder / "manifest.json").read_text(encoding="utf-8"))
        missing = [why for condition, why in manifest.get("requires", {}).items()
                   if not evaluate(condition, values, f"{folder.name}/manifest.json: ")]
        if missing:
            excluded[folder.name] = missing
        else:
            produced[folder.name] = folder / "SKILL.md"
    return produced, excluded


def outputs(profile: dict) -> dict:
    """{path relative to the root: (template, text)}; the managed block of CLAUDE.local.md as its block only."""
    values = context(profile)
    produced, excluded = skills(values)
    for name in sorted(set(produced) | set(excluded)):
        values[f"produced.{name.replace('-', '_')}"] = name in produced
    values["skills.produced"] = _bullets(f"`{name}`" for name in produced)
    values["skills.excluded"] = _bullets(f"`{name}`: {'; '.join(why)}" for name, why in excluded.items())
    files = {}
    for name, template in produced.items():
        files[f".claude/skills/{name}/SKILL.md"] = (template, render(template.read_text(encoding="utf-8"), values,
                                                                     f"{name}/SKILL.md"))
    block = TEMPLATES / "CLAUDE.local.md"
    files["CLAUDE.local.md"] = (block, render(block.read_text(encoding="utf-8"), values, "CLAUDE.local.md"))
    return files, excluded


def managed_block(text: str) -> str | None:
    if BEGIN not in text:
        return None
    start = text.index(BEGIN)
    if END not in text[start:]:
        raise SystemExit(f"CLAUDE.local.md: the line {BEGIN!r} without {END!r} after it (edited by hand?): put the "
                         f"end back, or remove the block, then /setup again")
    end = text.index(END, start) + len(END)
    return text[start:end]


def with_block(current: str | None, block: str) -> str:
    """CLAUDE.local.md with its managed block replaced, or added at the top; the rest untouched."""
    block = block.strip("\n")
    if not current:
        return block + "\n"
    old = managed_block(current)
    if old is None:
        return block + "\n\n" + current
    return current.replace(old, block, 1)


def plan(profile: dict, root: Path, force: bool) -> tuple:
    """What to write, what to remove, what is refused, and the skills left out."""
    files, excluded = outputs(profile)
    recorded = profile.get("outputs", {})
    writes, removals, refused, records = {}, [], [], {}
    for path, (template, text) in files.items():
        target = root / path
        current = target.read_text(encoding="utf-8") if target.is_file() else None
        if path == "CLAUDE.local.md":
            ours = managed_block(current) if current else None
            new = with_block(current, text)
            mine = text.strip("\n")
        else:
            ours, new, mine = current, text, text
        # Already what /setup writes (a run stopped before the profile was saved): nothing to refuse
        if ours is not None and not force and digest(ours) != digest(mine):
            if path not in recorded:
                refused.append(f"{path}: not written by /setup")
            elif digest(ours) != recorded[path]["sha256"]:
                refused.append(f"{path}: edited by hand since /setup wrote it")
        records[path] = {"sha256": digest(mine), "template": digest(template.read_text(encoding="utf-8"))}
        if new != current:
            writes[path] = (current, new)
    for path in sorted(set(recorded) - set(files)):
        target = root / path
        if target.is_file():
            if digest(target.read_text(encoding="utf-8")) == recorded[path]["sha256"] or force:
                removals.append(path)
            else:
                refused.append(f"{path}: no longer produced, but edited by hand: left in place")
    return writes, removals, refused, records, excluded


def main() -> None:
    zstool.start(sys.argv, host=True)
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--profile", type=Path, default=PROFILE)
    parser.add_argument("--out", type=Path, default=ROOT, help="the root to write into (default: the repository)")
    parser.add_argument("--dry-run", action="store_true", help="show the diff, write nothing")
    parser.add_argument("--force", action="store_true", help="also replace files edited by hand")
    parser.add_argument("--check", action="store_true", help="survey again, say what would change, write nothing")
    parser.add_argument("--mcp", help="with --check: the session's MCP servers, comma-separated")
    args = parser.parse_args()
    if not args.profile.is_file():
        raise SystemExit(f"no profile {args.profile}: /setup writes it (tools/setup/survey.py --save, then answers)")
    profile = json.loads(args.profile.read_text(encoding="utf-8"))
    if args.check:
        from survey import survey
        profile["survey"] = survey(args.mcp)
        args.dry_run = True
    try:
        writes, removals, refused, records, excluded = plan(profile, args.out, args.force)
    except TemplateError as error:
        raise SystemExit(f"template error: {error}")
    for path, (old, new) in writes.items():
        state = "new" if old is None else "changed"
        print(f"{state:<8} {path}")
        if args.dry_run:
            sys.stdout.writelines(difflib.unified_diff((old or "").splitlines(True), new.splitlines(True),
                                                       f"a/{path}", f"b/{path}"))
    for path in removals:
        print(f"removed  {path}")
    for name, why in excluded.items():
        print(f"skipped  {name}: {'; '.join(why)}")
    if not writes and not removals:
        print("nothing to change")
    if refused:
        print("REFUSED (nothing written; --force replaces them, with the user's agreement):", *refused,
              sep="\n  ", file=sys.stderr)
        raise SystemExit(1)
    if args.check and (writes or removals):
        raise SystemExit(1)
    if args.dry_run:
        return
    for path, (_, new) in writes.items():
        target = args.out / path
        target.parent.mkdir(parents=True, exist_ok=True)
        replace_text(target, new)
    for path in removals:
        (args.out / path).unlink()
        try:
            (args.out / path).parent.rmdir()
        except OSError:
            pass
    profile["outputs"] = records
    replace_text(args.profile, json.dumps(profile, indent=2, ensure_ascii=False) + "\n")


def replace_text(target: Path, text: str) -> None:
    """Written whole or not at all: a temporary file next to it, then renamed over it."""
    temporary = target.with_name(f".{target.name}.tmp")
    temporary.write_text(text, encoding="utf-8", newline="\n")
    os.replace(temporary, target)


if __name__ == "__main__":
    main()
