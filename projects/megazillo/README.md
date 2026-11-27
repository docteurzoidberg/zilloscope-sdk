# Megazillo

Afficheur mural 192 × 64 (6 panneaux HUB75 64 × 32 P2,5, carte Waveshare ESP32-S3-RGB-Matrix) sur le socle
zilloscope. Code repris le 2026-11-27 du dépôt `~/projects/megazillo` (commit `41971da`) et réécrit au format du socle
(étape M2 de `PLAN-SOCLE-COMMUN.md`) : mêmes dessins, mêmes effets, mêmes noms d'entités. Sans l'historique git, qui
reste dans l'ancien dépôt ; le matériel (boîtier Blender, impression, fiches techniques, sources PDF) et les études
y restent aussi.

| Dossier | Contenu |
|---|---|
| `esphome/components/megazillo_screens/` | un écran du socle par fichier : `splash` (le titre qui tombe), `waiting` (le radar), `notification`, `ota_stream` (OTA avec sa progression, attente et direct du flux), `offline` ; vues `clock_view` et `weather_view` (avec `weather_icons`) ; l'allure commune dans `style.h` ; enregistrement dans `screens.cpp` |
| `esphome/components/megazillo_effects/` | les 10 types d'effets (`fire` avec `block: 1, 2 ou 4`) ; `palette.h`, la palette de la Zillominee, propre au projet |
| `esphome/devices/megazillo.yaml` | YAML partagé : écrans, modes `clock`, `weather`, `effects`, les 12 effets sous leurs noms d'origine, entités |
| `esphome/devices/megazillo-waveshare.yaml` | matériel : ESP32-S3, PSRAM octale, `hub75`, Wi-Fi, API, OTA, heure, diagnostics (appareil seul) |
| `esphome/devices/megazillo.simulator.json` | simulateur : page 8773, API 6057, E1.31 5588, adresse MAC propre |
| `tests/witness/` | `scenario.txt` ; `megazillo.witness`, enregistré sur l'ancien firmware avant le déménagement (étape M1) ; `megazillo-port.witness`, celui du port |

## Témoin

`tools/run-tests.sh` rejoue le scénario (5 305 pas) sur le contrôleur du socle (`tests/megazillo_witness_test.cpp`,
configuré par `megazillo.yaml`) et compare chaque image à `megazillo-port.witness` : tout écart fait échouer le test.
Après un changement voulu d'un dessin : `tools/run-tests.sh --record-witness`. Le test dit aussi, pour information,
quelles sections s'écartent de l'ancien firmware (`megazillo.witness`). Le rendu n'a pas à rester identique au pixel
(décision du 2026-11-27) ; au passage sur le socle, les écarts sont :

| Sections | Cause |
|---|---|
| démarrage (`boot_syncing`, `boot_starting`, `splash`) | ordre du socle : le titre d'abord, puis le radar s'il faut attendre |
| `effect_snow`, `effect_aliens`, `effect_sunset` | table des sinus du socle écrite en dur (Megazillo la calculait en float) ; vérifié : avec l'ancien calcul, identiques |
| `effect_aurora` | la même table, et l'atténuation des rideaux écrite en dur au lieu de `std::exp` |
| icônes météo (`weather_sunny`, `partlycloudy`, `rainy`, `pouring`, `snowy`, `lightning_rainy`, `fog`) | `fx::sin_phase` / `cos_phase` au lieu de `std::sin` / `std::cos` |
| `weather_unavailable`, et la météo de `stream_terminated` | le mode météo du socle lit « unavailable » comme une absence : « -- » au lieu de « UNAVAILABLE » |
| `ota` | l'écran montre la progression et le résultat que le socle lui donne (`UPDATED`, `FAILED`) |

Plus aucun appel à `std::sin`, `std::cos` ou `std::exp` : l'ESP32 et les miroirs WebAssembly calculent les mêmes
pixels.

## À faire

- Carte de HA, Megazillo dans l'add-on « Zilloscope Cast » et retrait de « Megazillo Cast » : étape M4.
