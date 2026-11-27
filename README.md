# Zilloscope common

Dépôt unique des afficheurs Zillo : le **socle** commun (firmware ESPHome, simulateur WebAssembly, carte Home
Assistant, relais E1.31, diffusion DLNA, add-on HA, outils et skills) et les **projets** d'afficheurs qui s'en
servent, chacun avec ses écrans, ses animations, son YAML et son matériel.

Noms :

- **Zilloscope** : le nom générique, celui de la famille d'afficheurs et du socle commun (préfixe `zilloscope` dans
  le code, carte `zilloscope-card`). Ce n'est pas un afficheur.
- **Zillominee** : la version 35 × 25 (WS2812, ESP32), un projet d'afficheur (`projects/zillominee/`).
- **Megazillo** : la version 192 × 64 (HUB75, ESP32-S3), un autre projet.

Créé le 2026-11-27 : structure en place (dossiers vides gardés par `.gitkeep`), pas encore de code. L'étude et les étapes sont dans deux plans, rangés pour l'instant dans
le dépôt de Megazillo (`~/projects/megazillo/`) :

- `PLAN-SOCLE-COMMUN.md` : le socle, et Megazillo qui déménage dessus (premier temps) ;
- `PLAN-ZILLOMINEE.md` : le portage de la Zillominee sur le même socle (deuxième temps).

Disposition prévue :

```
components/        socle ESPHome : cœur, modes (clock, weather), effets et écrans communs, liaison
sim/  web/         simulateur, carte HA, miroir
tools/             conversion des polices et des images, scripts de compilation
relay/  cast/      relais E1.31 et diffusion DLNA
addon/             add-on Home Assistant, plusieurs afficheurs
.claude/skills/    skills Claude Code du dépôt (simulator), chargés dans les sessions ouvertes ici
projects/
  megazillo/       192 x 64, HUB75 (déménagé depuis ~/projects/megazillo)
  zillominee/      35 x 25, WS2812
```

Préfixe du socle dans le code : `zilloscope` (`namespace zilloscope`, bloc YAML `zilloscope:`, composants
`zilloscope_*`, carte `custom:zilloscope-card`).

Langue : code, identifiants, commentaires, noms de fichiers et messages de commit en anglais ; documents en
français.
