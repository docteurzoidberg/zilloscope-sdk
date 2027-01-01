---
name: card-deploy
description: Deploy the Home Assistant card of the zilloscope displays (custom:zilloscope-card) and the projects' mirror modules (<project>.js) to the user's Home Assistant — build, copy of the changed files only, the dashboard resource's version raised when the card itself changed, check in the browser. Load it before copying the card or a module to Home Assistant, after a change of the YAML, of a screen, of an effect or of web/card/, or when a card reports "built from another configuration or code".
---
<!-- Produced by /setup on {{date}} from .claude/setup/templates/card-deploy/: run /setup again rather than editing this file. -->

# Deploy the card and the mirror modules

What Home Assistant serves under `/local/zilloscope/` (the folder `/config/www/zilloscope/`):

| File | Source | Address loaded | After a change |
|---|---|---|---|
| `zilloscope-card.js` | `web/card/zilloscope-card.ts` (Vite) | the dashboard resource `/local/zilloscope/zilloscope-card.js?v=<n>` | copy **and raise `<n>`** |
| `<project>.js` | `build/wasm/<project>_web.mjs` (the mirror, WebAssembly inlined) | by the card: `<project>.js?v=<fingerprint of the device>&abi=<version of the calls>` | copy, nothing else |
| `assets/<name>-<digest>` | `build/generated/<project>/assets/` (an effect's pack of pictures, `components/zilloscope/assets.h`) | by the mirror module, when the effect starts | copied with the module; its name changes with its content |

The fingerprint changes with the YAML **and** with the code that draws (`registry.code_digest`): a module built again
has a new address, the browser's cache does not hide it. Never `testbed.js` on Home Assistant.

The user's Home Assistant: {{ha.url}} ({{ha.kind.label}}; `ZS_HA_HOST` in `.env`, keys described in `.env.example`).
Each project's dashboard is produced by `projects/<project>/home-assistant/dashboard.py` (`--json` for
`lovelace/config/save`, `--lang` for the labels' language, else `ZS_LANG`); where they are in Home Assistant: `CLAUDE.local.md`. The "simulator" views have the test
bench in the card (option `simulator`, the simulator's page on the PC): the simulator must run to show it.

## 1. Build and copy

```bash
cd {{paths.root}}
{{python}} tools/deploy_card.py --dry-run          # builds, compares with Home Assistant (SHA-256), copies nothing
{{python}} tools/deploy_card.py                    # every display (but testbed)
{{python}} tools/deploy_card.py zillominee         # one module (plus the card)
{{python}} tools/deploy_card.py --no-build         # copies what is already in build/card/
```

The script builds each project's mirror (`tools/build_wasm.py <project> web`, log
`{{paths.cache}}/deploy-card.log`), the card (`npm run card`), then copies only the files whose content differs from
Home Assistant's: the packs, the modules, then the card. With every display deployed, it also removes from `assets/` the
packs no module asks for any more (never another file). It shows each module's fingerprint. A line `zilloscope-card.js changed: raise the version…` calls
for step 2.

<!-- if ha.copy == "smb" -->
Copy method `smb` (`ZS_HA_COPY` in `.env`): the Samba share `config` (`ZS_HA_SAMBA`), with the user and password of
`ZS_HA_SMB_USER` and `ZS_HA_SMB_PASSWORD`.
<!-- elif ha.copy == "unc" -->
Copy method `unc` (`ZS_HA_COPY` in `.env`): the Samba share `config` by its UNC path (`ZS_HA_SAMBA`), with the
credentials Windows keeps.
<!-- elif ha.copy == "ssh" -->
Copy method `ssh` (`ZS_HA_COPY` in `.env`): the SSH add-on (`ZS_HA_SSH`), with the user's key.
<!-- elif ha.copy == "mount" -->
Copy method `mount` (`ZS_HA_COPY` in `.env`): the folder `config/` of `ZS_HA_MOUNT`, mounted by the system.
<!-- else -->
Copy method `manual` (`ZS_HA_COPY` in `.env`): the script copies nothing and lists which files go where. Give that
list to the user, who copies them into `/config/www/zilloscope/` as the documentation says (Home Assistant: The
card, `user/home-assistant/card`), and wait until they say it is done. `--dry-run` cannot compare either.
<!-- end -->

The module must have the same fingerprint as the device that publishes the state: restart the simulator too
(`{{python}} tools/simulator.py <project> restart`, skill `simulator`); the real device changes only with its
firmware.

## 2. Raise the resource's version (only if the card changed)

<!-- if ha.token -->
With the token of `.env` (`ZS_HA_TOKEN`):

```bash
{{python}} tools/ha_api.py card-resource           # the resource's current address
{{python}} tools/ha_api.py card-resource --bump    # raises its ?v=
```
<!-- end -->
<!-- if mcp.browser -->
<!-- if ha.token -->

Or through the driven browser (MCP `{{mcp.browser.server}}`), in a Home Assistant tab (`evaluate_script`):
<!-- else -->
Through the driven browser (MCP `{{mcp.browser.server}}`), in a Home Assistant tab (`evaluate_script`):
<!-- end -->

```js
async () => {
  const hass = document.querySelector('home-assistant').hass;
  const resources = await hass.callWS({type: 'lovelace/resources'});
  const card = resources.find(r => r.url.startsWith('/local/zilloscope/zilloscope-card.js'));
  const v = Number(new URL(card.url, location.origin).searchParams.get('v') || 0) + 1;
  const url = `/local/zilloscope/zilloscope-card.js?v=${v}`;
  await hass.callWS({type: 'lovelace/resources/update', resource_id: card.id, res_type: card.type, url});
  return url;
}
```
<!-- end -->
<!-- if not ha.token and not mcp.browser -->
Without a token or a driven browser, the user does it: in Home Assistant, Settings, Dashboards, menu ⋮, Resources,
the resource `/local/zilloscope/zilloscope-card.js?v=<n>`, `<n>` raised by one (the documentation: Home Assistant:
The card, `user/home-assistant/card`). Ask them, and wait until they say it is done.
<!-- end -->

Then reload the dashboard's tab. Changing a resource is visible to the user:
<!-- if ha.changes == "tasks" -->
do it only within a task they asked for (deploying the card).
<!-- else -->
do it only when they asked for it explicitly.
<!-- end -->

## 3. Check

<!-- if mcp.browser -->
Through the driven browser (MCP `{{mcp.browser.server}}`), in the dashboard's tab (`evaluate_script`<!-- if mcp.browser.chrome -->, `waitForStableDom: false`<!-- end -->): the
addresses loaded and the card's message.

```js
async () => {
  await new Promise(r => setTimeout(r, 5000));
  const find = (root) => { for (const el of root.querySelectorAll('*')) { if (el.tagName === 'ZILLOSCOPE-CARD') return el;
    if (el.shadowRoot) { const f = find(el.shadowRoot); if (f) return f; } } return null; };
  const message = find(document)?.shadowRoot?.querySelector('.message');
  return { loaded: performance.getEntriesByType('resource').map(e => e.name).filter(n => n.includes('/zilloscope/')),
           message: message && !message.hidden ? message.textContent : null };
}
```

Expected: `<project>.js?v=<fingerprint shown by the script>&abi=…` and no message. Then a screenshot, to see the display
drawn. Go back to the simulator's tab afterwards if a demonstration is going on.
<!-- else -->
Ask the user to reload the dashboard and to say what the card shows. Expected: the display drawn, and no message
under it. A message "built from another configuration or code": see the pitfalls.
<!-- end -->

## Pitfalls

- **Message "built from another configuration or code"** right after a copy: the device (or the simulator) still
  publishes the old fingerprint, or the browser loaded the old module under the new address before the copy.
  Restart the simulator. The card reads the module again by itself, without cache, while the fingerprints differ
  (after a minute, then twice as long each time while the file stays the same, up to an hour): wait a minute. Still there: reload once without cache in the tab:
  `await fetch('/local/zilloscope/<project>.js?v=<fingerprint>&abi=<n>', {cache: 'reload'}); location.reload()` (the
  address the card loaded, step 3).
- **Message "a mirror module of version N, this code calls version M"**: the card was copied without the modules
  built with it (the version of their calls, `zsm_abi`, changed): copy the modules (`deploy_card.py` copies both).
- **`sim/mirror/mirror.cpp` changed alone** (the module's glue, absent from the device): the fingerprint does not
  change, same reload without cache.
- **A real device and a simulator of the same project**: one module `<project>.js`. If they publish different
  fingerprints (a firmware older than the code), the card of one of them says so: it is the device to update, not the
  module.
<!-- if ha.copy != "manual" -->
- A copy that fails (connection refused, share or folder not found): Home Assistant, or the way to it
  (`ZS_HA_COPY`), does not answer; `{{python}} tools/doctor.py` checks it.
<!-- end -->
- Never touch the other files of `/config/www/`, never read `secrets.yaml`.
