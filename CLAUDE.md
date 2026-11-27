# Zilloscope common : consignes pour Claude

Dépôt unique des afficheurs Zillo : le **socle** à la racine (tout sauf l'affichage lié à la résolution), les
**projets** d'afficheurs dans `projects/<nom>/` (écrans, animations, YAML, matériel, documents). Plan :
`PLAN-SOCLE-COMMUN.md` (pour l'instant dans `~/projects/megazillo/`). Chaque projet a son propre `CLAUDE.md`.

## Langue

- Code, identifiants, commentaires, noms de fichiers et de dossiers, scripts, YAML, messages de commit : **anglais**.
- Documents (`*.md`) et échanges : **français**.

## Règles du socle

- Préfixe du socle : `zilloscope` (`namespace zilloscope`, bloc YAML `zilloscope:`, composants `zilloscope_*`).
- Code commun en C++17 **sans dépendance de plateforme** (ni ESPHome, ni ESP-IDF, ni Emscripten) ; la liaison
  ESPHome est dans les fichiers `*_esphome.*`, exclus de la compilation WebAssembly.
- Composants ESPHome **à plat** : ESPHome ne compile que les fichiers à la racine d'un composant.
- **Pas de lambdas** dans le YAML : le simulateur et le miroir ne pourraient pas les exécuter.
- **Déterminisme** : pas d'affichage de 33 ms, numérotés depuis l'epoch ; hasard seulement par le `Rng` donné à chaque scène ;
  l'appareil, le simulateur et le miroir de la carte dessinent les mêmes pixels au même pas.
- Rien de propre à une résolution dans le socle : les écrans et les animations dessinés pour une taille vont dans
  leur projet. Le socle ne fournit aucun écran : chaque projet les implémente tous, sinon sa configuration est
  refusée (décision du 2026-11-27).
- Ne pas compiler ni flasher de firmware sans demande explicite. Charger le skill `esphome` avant tout YAML.
