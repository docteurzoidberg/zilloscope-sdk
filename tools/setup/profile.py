#!/usr/bin/env python3
"""/setup's profile (.claude/setup/profile.json, out of git): shows it, records the interview's answers.

    tools/setup/profile.py show            the survey in short, then the answers
    tools/setup/profile.py answers FILE    merges the answers of a JSON file into the profile, checked first
    tools/setup/profile.py answers JSON    the same, the JSON given as the argument (not from PowerShell 5, which
                                           drops its double quotes)

The answers (see tools/setup/render.py): {"date", "language", "projects", "devices", "ha": {"kind", "changes"},
"mdns", "notes"}. Only what .env cannot hold: Home Assistant's address, the copy method, the token and the build
tools' mode are in .env (tools/setup/settings.py), and the survey reads them there. The date defaults to today.
"""
import datetime
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(Path(__file__).resolve().parent))

import zstool  # noqa: E402
from render import PROFILE, context  # noqa: E402

USAGE = __doc__.split("\n\n")[1]
KEYS = {"date": str, "language": str, "projects": list, "devices": list, "ha": dict, "mdns": str, "notes": list}


def load(path: Path = PROFILE) -> dict:
    if not path.is_file():
        raise SystemExit(f"no profile {path}: tools/setup/survey.py --save first")
    return json.loads(path.read_text(encoding="utf-8"))


def merge(profile: dict, answers: dict, today: str | None = None) -> dict:
    """The profile with these answers merged in, checked; raises SystemExit on a wrong answer."""
    for key, value in answers.items():
        if key not in KEYS:
            raise SystemExit(f"answers: unknown key {key!r}; expected {', '.join(KEYS)}")
        if not isinstance(value, KEYS[key]):
            raise SystemExit(f"answers: {key} must be a {KEYS[key].__name__}")
    merged = {**profile.get("answers", {}), **answers}
    merged["ha"] = {**profile.get("answers", {}).get("ha", {}), **answers.get("ha", {})}
    merged["date"] = answers.get("date") or today or datetime.date.today().isoformat()
    known = set(profile["survey"]["projects"])
    for key in ("projects", "devices"):
        unknown = sorted(set(merged.get(key, [])) - known)
        if unknown:
            raise SystemExit(f"answers: {key}: no such project in projects/: {', '.join(unknown)}")
    stray = sorted(set(merged.get("devices", [])) - set(merged.get("projects", [])))
    if stray:
        raise SystemExit(f"answers: devices not among the projects: {', '.join(stray)}")
    result = {**profile, "answers": merged}
    if "language" in merged:  # complete: the same checks render.py makes (kinds, choices, Home Assistant's kind)
        context(result)
    return result


def summary(profile: dict) -> str:
    from zstool.doctor import human
    survey = profile["survey"]
    mcp = survey["mcp"]
    servers = "unknown" if mcp["servers"] is None else (", ".join(mcp["servers"]) or "none")
    ha = survey["ha"]
    lines = [human(survey["doctor"]),
             f"python      {survey['python']}",
             f"MCP         {servers} (Home Assistant: {mcp['home_assistant']}, browser: {mcp['browser']})",
             f"HA kind     {ha['kind'] or 'unknown'}{' ' + ha['version'] if ha['version'] else ''}; "
             f"token {'set' if ha['token'] else 'not set'}",
             f"PC address  {'set' if survey['env']['pc_host'] else 'not set'} (ZS_PC_HOST)",
             f"projects    {' '.join(survey['projects']) or 'none'}",
             f"before      profile {'yes' if survey['profile'] else 'no'}, CLAUDE.local.md "
             f"{'yes' if survey['claude_local'] else 'no'}",
             "answers     " + json.dumps(profile.get("answers", {}), ensure_ascii=False)]
    return "\n".join(lines)


def main(argv) -> None:
    zstool.start(sys.argv, host=True)
    if argv == ["show"]:
        print(summary(load()))
    elif len(argv) == 2 and argv[0] == "answers":
        source = Path(argv[1])
        try:
            text = source.read_text(encoding="utf-8-sig") if source.suffix == ".json" else argv[1]
            answers = json.loads(text)
        except OSError as error:
            raise SystemExit(f"answers: {error}")
        except ValueError as error:
            raise SystemExit(f"answers: not JSON: {error}")
        if not isinstance(answers, dict):
            raise SystemExit("answers: a JSON object")
        profile = merge(load(), answers)
        PROFILE.write_text(json.dumps(profile, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        print("answers saved: " + json.dumps(profile["answers"], ensure_ascii=False))
    else:
        raise SystemExit(USAGE)


if __name__ == "__main__":
    main(sys.argv[1:])
