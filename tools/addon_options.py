#!/usr/bin/env python3
"""The Zilloscope Cast add-on's display entries, from the displays' files (see zstool.addon_options).

    tools/addon_options.py [project...]         the entries of the projects (all but testbed), as JSON: the add-on's
                                                displays option for a new installation
    tools/addon_options.py check [project...]   compares the add-on's options in Home Assistant with the projects'
                                                files (ZS_HA_TOKEN); exit 1 when they disagree

Reading only: to replace the add-on's options, tools/ha_api.py addon options --write FILE, when the user asks."""
import json
import sys

import zstool
from zstool import addon_options, ha_api

USAGE = __doc__.split("\n\n")[1]


def main(argv) -> None:
    zstool.start(argv, host=True)
    args = argv[1:]
    if args[:1] in (["-h"], ["--help"]):
        raise SystemExit(USAGE)
    if args[:1] != ["check"]:
        projects = addon_options.projects_named(args)
        print(json.dumps(addon_options.entries(projects, addon_options.pc_host()), indent=2, ensure_ascii=False))
        return
    projects = addon_options.projects_named(args[1:])
    with ha_api.Session() as session:
        options = session.supervisor(f"/addons/{ha_api.ADDON}/info")["options"]
    problems = addon_options.differences(options, projects, addon_options.relay_port())
    for key in addon_options.missing(options, projects):
        print(f"{key}: not in the add-on (none to compare)")
    for problem in problems:
        print(problem)
    if problems:
        raise SystemExit(1)
    print(f"the add-on's entries agree with {', '.join(projects)}")


if __name__ == "__main__":
    main(sys.argv)
