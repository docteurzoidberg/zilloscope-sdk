# Megazillo : consignes pour Claude

Projet d'afficheur 192 × 64 sur le socle zilloscope (`CLAUDE.md` à la racine du dépôt : ses règles s'appliquent
ici). Squelette créé par `tools/new_display.py` (skill `new-display`), puis le code de Megazillo repris de
son dépôt d'origine (chemin local : `CLAUDE.local.md` de la racine) et réécrit au format du socle (2026-11-27) ; cet ancien dépôt garde le matériel, les études et
l'historique. Ne pas compiler ni flasher sans demande explicite.

- Écrans, vues et effets propres à cette taille : `esphome/components/megazillo_screens/` (une classe du socle par
  écran) et `megazillo_effects/` (namespace `megazillo`) ; un fichier `<type>.cpp` / `<type>.h` et une fonction
  `register_<type>` par effet ; la palette du projet dans `megazillo_effects/palette.h`.
- YAML partagé par l'appareil et le simulateur : `esphome/devices/megazillo.yaml` ; matériel :
  `megazillo-waveshare.yaml` (secrets `wifi_ssid`, `wifi_password`, `megazillo_api_key`, jamais lus).
- Les noms des effets fixent leur hasard : les changer change leurs images.
- Témoin : `tools/run_tests.py` (voir `README.md`) ; un écart avec `megazillo-port.witness` est une régression, ou un
  changement voulu : alors `tools/run_tests.py --record-witness`.
- Code au format du socle : en-têtes qualifiés `zilloscope::`, `using namespace zilloscope;` seulement dans les `.cpp` ;
  pas de `std::sin` / `cos` / `exp` (l'ESP32 et WebAssembly arrondissent différemment) : `fx::isin`, `fx::sin_phase`,
  `fx::cos_phase` ou une table écrite en dur.
- Simulateur : skill `simulator` (`tools/simulator.py megazillo build`, `run`, `test`) ; ports dans
  `esphome/devices/megazillo.simulator.json`.
- Code, identifiants, commentaires, YAML, messages de commit : anglais ; documents et échanges : français.
