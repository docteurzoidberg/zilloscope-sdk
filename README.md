# Zilloscope common

Dépôt unique des afficheurs Zillo : le **socle** commun (firmware ESPHome, simulateur WebAssembly, carte Home
Assistant, relais E1.31, diffusion DLNA, add-on HA, outils et skills) et les **projets** d'afficheurs qui s'en
servent, chacun avec ses écrans, ses animations, son YAML et son matériel.

Noms :

- **Zilloscope** : le nom générique, celui de la famille d'afficheurs et du socle commun (préfixe `zilloscope` dans
  le code, carte `zilloscope-card`). Ce n'est pas un afficheur.
- **Zillominee** : la version 35 × 25 (WS2812, ESP32), un projet d'afficheur (`projects/zillominee/`).
- **Megazillo** : la version 192 × 64 (HUB75, ESP32-S3), un autre projet.

Créé le 2026-11-27. L'étude et les étapes sont dans deux plans, venus du dépôt de Megazillo le 2026-11-27 :

- `PLAN-SOCLE-COMMUN.md` : le socle, et Megazillo qui déménage dessus ;
- `projects/zillominee/PLAN-ZILLOMINEE.md` : le portage de la Zillominee sur le même socle.

Les plans d'avant le socle (`PLAN-SIM.md`, `PLAN-RELAY.md`) sont gardés pour l'historique dans `docs/history/`.

Disposition :

```
components/        socle ESPHome : cœur, modes (clock, weather, effects), polices, effets graphiques, liaison
sim/  web/         simulateur (WebAssembly + serveur Node), page, carte HA, miroir
tools/             configuration des projets, compilation, polices, nouvel afficheur, déploiement de la carte
addon/             add-on Home Assistant « Zilloscope Cast » : relais E1.31 et diffusion DLNA, plusieurs afficheurs
tests/             tests natifs et afficheur de test du socle (testbed, 192 x 64)
docs/              documents communs : normes (standards/e131/), plans d'avant le socle (history/)
upstream/          contributions aux projets amont (esphome-e131-priority/ : PR ESPHome des priorités sACN)
.claude/skills/    skills Claude Code du dépôt, chargés dans les sessions ouvertes ici
projects/
  zillominee/      35 x 25, WS2812
  megazillo/       192 x 64, HUB75 (repris de ~/projects/megazillo, qui garde le matériel)
```

| Skill du dépôt | Rôle |
|---|---|
| `simulator` | construire, lancer, tester les simulateurs (`simulator.sh`) |
| `card-deploy` | copier la carte et les modules miroirs sur HA (`tools/deploy-card.sh`) |
| `cast-addon` | compiler et redéployer l'add-on, ajouter un afficheur à ses options |
| `new-display` | créer un projet d'afficheur (`tools/new_display.py`) et le mener jusqu'à HA |

Préfixe du socle dans le code : `zilloscope` (`namespace zilloscope`, bloc YAML `zilloscope:`, composants
`zilloscope_*`, carte `custom:zilloscope-card`).

Langue : code, identifiants, commentaires, noms de fichiers et messages de commit en anglais ; documents en
français.

## Licence

[MIT](LICENSE), sauf les polices de `assets/fonts/` et leurs conversions dans `components/zilloscope_fonts/`, qui
gardent chacune leur licence (voir `assets/fonts/README.md`).
