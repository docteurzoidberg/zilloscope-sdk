# Megazillo

Afficheur mural 192 × 64 (6 panneaux HUB75 64 × 32 P2,5, carte Waveshare ESP32-S3-RGB-Matrix) sur le socle
zilloscope. Code repris le 2026-11-27 du dépôt d'origine de Megazillo (commit `41971da`, dépôt à publier) et réécrit au format du socle :
mêmes dessins, mêmes effets, mêmes noms d'entités. Sans l'historique git, qui
reste dans l'ancien dépôt ; le matériel (boîtier Blender, impression, fiches techniques, sources PDF) et les études
y restent aussi.

| Dossier | Contenu |
|---|---|
| `esphome/components/megazillo_screens/` | un écran du socle par fichier : `splash` (le titre qui tombe), `waiting` (le radar), `notification`, `ota_stream` (OTA avec sa progression, attente et direct du flux), `offline` ; vues `clock_view` et `weather_view` (avec `weather_icons`) ; l'allure commune dans `style.h` ; enregistrement dans `screens.cpp` |
| `esphome/components/megazillo_effects/` | les 10 types d'effets (`fire` avec `block: 1, 2 ou 4`) ; `palette.h`, la palette de la Zillominee, propre au projet |
| `esphome/devices/megazillo.yaml` | YAML partagé : écrans, modes `clock`, `weather`, `effects`, les 12 effets sous leurs noms d'origine, entités |
| `esphome/devices/megazillo-waveshare.yaml` | matériel : ESP32-S3, PSRAM octale, `hub75`, Wi-Fi, API, OTA, heure, diagnostics (appareil seul) |
| `esphome/devices/megazillo.simulator.json` | simulateur : page 8773, E1.31 5588 ; l'identité de l'ancien simulateur, que HA connaît (« Megazillo Simulator » : API 6054, MAC `02:4D:5A:00:00:01`, mDNS) |
| `home-assistant/` | `dashboard.py` écrit `build/dashboards/megazillo.yaml` (hors git, adresses tirées du `.env` de la racine), le tableau « Megazillo » de HA (`/lovelace-tests`) : la carte `zilloscope-card` (`device: Megazillo Simulator`, relais `/ws/megazillo_sim`), commandes, modes, effets |
| `tests/witness/` | `scenario.txt` et `megazillo-port.witness`, le témoin du port |

## Témoin

`tools/run_tests.py` rejoue le scénario (5 305 pas) sur le contrôleur du socle (`tests/megazillo_witness_test.cpp`,
configuré par `megazillo.yaml`) et compare chaque image à `megazillo-port.witness` : tout écart fait échouer le test.
Après un changement voulu d'un dessin : `tools/run_tests.py --record-witness`. Le rendu n'avait pas à rester
identique à celui de l'ancien firmware (décision du 2026-11-27). Au passage sur le socle, 17 sections du scénario s'en
sont écartées. Le témoin enregistré sur l'ancien firmware, `megazillo.witness`, a servi à les relever ; il a été retiré
le 2026-11-29 et reste dans l'historique de git. Les écarts :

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

## Dans Home Assistant (2026-11-27)

- **Simulateur** : l'appareil ESPHome « Megazillo Simulator » de l'ancien dépôt, repris tel quel (mêmes nom, MAC, port
  et clé, copiée dans `web/simulator/.state/megazillo/api_key`) : entités `*.megazillo_simulator_*`, services
  `esphome.megazillo_sim_*`.
- **Carte** : `zilloscope-card` et le module `megazillo.js` (skill `card-deploy`) ; l'ancienne `megazillo-card` n'est
  plus une ressource du tableau de bord.
- **Add-on « Zilloscope Cast »** : afficheurs `Megazillo` (univers 1 à 73, `megazillo.local`, en attente de
  l'appareil) et `Megazillo Sim` (201 à 273, le simulateur sur le port 5588 du PC) ; lecteurs `media_player.megazillo`
  et `media_player.megazillo_sim`. « Megazillo Cast » est désinstallé.

## À faire

- La vue de l'appareil réel dans `dashboard.py`, une fois le firmware sur la carte Waveshare (compilation et flash
  seulement sur demande).
