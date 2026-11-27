# Megazillo : consignes pour Claude

Projet d'afficheur 192 × 64 sur le socle zilloscope (`CLAUDE.md` à la racine du dépôt : ses règles s'appliquent
ici). Squelette créé par `tools/new_display.py` (skill `new-display`), puis le code de Megazillo repris de
`~/projects/megazillo` et réécrit au format du socle (2026-11-27) ; cet ancien dépôt garde le matériel, les études et
l'historique. Ne pas compiler ni flasher sans demande explicite.

- Écrans, vues et effets propres à cette taille : `esphome/components/megazillo_screens/` et `megazillo_effects/`
  (namespace `megazillo`) ; un fichier `<type>.cpp` / `<type>.h` et une fonction `register_<type>` par effet.
- YAML partagé par l'appareil et le simulateur : `esphome/devices/megazillo.yaml` ; matériel :
  `megazillo-waveshare.yaml` (secrets `wifi_ssid`, `wifi_password`, `megazillo_api_key`, jamais lus).
- Les noms des effets fixent leur hasard : les changer change leurs images.
- Témoin : `tools/run-tests.sh` (voir `README.md`) ; tout écart nouveau est une régression, ou à expliquer dans
  `kExpected` de `tests/megazillo_witness_test.cpp`.
- Simulateur : skill `simulator` (`simulator.sh megazillo build`, `run`, `test`) ; ports dans
  `esphome/devices/megazillo.simulator.json`.
- Code, identifiants, commentaires, YAML, messages de commit : anglais ; documents et échanges : français.
