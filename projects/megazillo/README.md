# Megazillo

Afficheur mural 192 × 64 (6 panneaux HUB75 64 × 32 P2,5, carte Waveshare ESP32-S3-RGB-Matrix) sur le socle
zilloscope. Code repris le 2026-11-27 du dépôt `~/projects/megazillo` (commit `41971da`) et réécrit au format du socle
(étape M2 de `PLAN-SOCLE-COMMUN.md`) : mêmes dessins, mêmes effets, mêmes noms d'entités. Sans l'historique git, qui
reste dans l'ancien dépôt ; le matériel (boîtier Blender, impression, fiches techniques, sources PDF) et les études
y restent aussi.

| Dossier | Contenu |
|---|---|
| `esphome/components/megazillo_screens/` | dessins de Megazillo (`screens.cpp`, `weather_icons.cpp`), titre qui tombe (`splash_screen`, emplacement `splash`), radar (`boot_screen`, emplacement `waiting`), adaptateurs vers le registre (`registry.cpp`) |
| `esphome/components/megazillo_effects/` | les 10 types d'effets (`fire` avec `block: 1, 2 ou 4`), `kit.h` (noms du socle dans le namespace `megazillo`, palette de la Zillominee) |
| `esphome/devices/megazillo.yaml` | YAML partagé : écrans, modes `clock`, `weather`, `effects`, les 12 effets sous leurs noms d'origine, entités |
| `esphome/devices/megazillo-waveshare.yaml` | matériel : ESP32-S3, PSRAM octale, `hub75`, Wi-Fi, API, OTA, heure, diagnostics (appareil seul) |
| `esphome/devices/megazillo.simulator.json` | simulateur : page 8773, API 6057, E1.31 5588, adresse MAC propre |
| `tests/witness/` | témoin : `scenario.txt` et `megazillo.witness`, enregistré sur l'ancien firmware avant le déménagement (étape M1) |

## Témoin

`tools/run-tests.sh` rejoue le scénario sur le contrôleur du socle (`tests/megazillo_witness_test.cpp`, configuré par
`megazillo.yaml`) et compare l'image de chacun des 5 305 pas avec celle de l'ancien firmware. Tout est identique
sauf des écarts expliqués, dont le nombre de pas est figé dans le test :

| Sections | Pas | Cause |
|---|---|---|
| `boot_syncing`, `boot_starting`, `splash` | 261 | ordre du socle : le titre d'abord, puis le radar s'il faut attendre |
| `effect_snow`, `effect_aliens`, `effect_aurora`, `effect_sunset` | 128 | table des sinus du socle écrite en dur (Megazillo la calculait en float) ; vérifié : avec l'ancien calcul, identiques |
| `weather_unavailable`, `stream_terminated` | 80 | le mode météo du socle lit « unavailable » comme une absence : « -- » au lieu de « UNAVAILABLE » |

## À faire

- Carte de HA et retrait de l'add-on « Megazillo Cast » : étape M4.
- Déterminisme entre l'ESP32 et les miroirs : `std::exp` (`aurora`), `std::sin` / `std::cos` (`plasma`, icônes météo,
  écran hors ligne) dépendent de la bibliothèque mathématique ; à remplacer par des tables, comme le socle l'a fait
  pour `fx` (cela changera ces pixels : réenregistrer alors les écarts du témoin).
