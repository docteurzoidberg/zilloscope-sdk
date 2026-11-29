<!-- zilloscope-setup:begin -->
## This installation (written by /setup on {{date}}: run /setup again to change it, not this block)

- **Reply in {{language}}.** The repository's files stay in English (`CLAUDE.md`).
- **This machine**: {{os.label}}; Python is started by `{{python}}`; the build tools:
<!-- if docker -->
  the repository's Docker image (`ZS_TOOLCHAIN=docker`; `{{python}} tools/toolchain.py version`).
<!-- else -->
  this machine's (`ZS_TOOLCHAIN=local`).
<!-- end -->
  Every setting is in `.env` (keys in `.env.example`); `{{python}} tools/doctor.py` checks them.
- **Displays**: {{projects}}; real devices: {{devices}}. Their simulators' ports: `{{python}} tools/simulator.py list`.
<!-- if ha -->
- **Home Assistant**: {{ha.url}} ({{ha.kind.label}}).
  - Copying the card<!-- if ha.supervisor --> and the add-on<!-- end -->: method `{{ha.copy}}` (`ZS_HA_COPY`).
<!-- if ha.copy == "manual" -->
    The skills build the files and say what to copy where; the user copies them.
<!-- end -->
<!-- if ha.token -->
  - Acting in Home Assistant: the token of `.env` (`tools/ha_api.py`), never shown.
<!-- elif mcp.home_assistant or mcp.browser -->
  - Acting in Home Assistant: no token; the MCP servers of the session.
<!-- else -->
  - Acting in Home Assistant: by hand. The skills give the steps and the documentation's page; the user does them.
<!-- end -->
<!-- if ha.changes == "tasks" -->
  - **Changes visible in Home Assistant** (copies, the card's resource, the add-on's update, options, restart): only
    within a task the user asked for, never on Claude's own initiative. No restart of Home Assistant without their
    agreement.
<!-- else -->
  - **Changes visible in Home Assistant** (copies, the card's resource, the add-on's update, options, restart): only
    when the user asks for that change explicitly. No restart of Home Assistant without their agreement.
<!-- end -->
<!-- if mdns == "ask" -->
  - **mDNS of the simulators**: never without asking the user (Home Assistant would discover a new device).
<!-- else -->
  - **mDNS of the simulators**: allowed.
<!-- end -->
<!-- else -->
- **No Home Assistant**: simulators and their pages only.
<!-- end -->
- **Skills produced** (from `.claude/setup/templates/`):
{{skills.produced}}
- **Skills not produced**:
{{skills.excluded}}
- **Notes**:
{{notes}}
<!-- zilloscope-setup:end -->
