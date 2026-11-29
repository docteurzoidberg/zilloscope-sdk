# ESPHome : la Zillominee

Tout ce que compile ESPHome pour la Zillominee (35 × 25, WS2812, ESP32 sans PSRAM). Le socle (`components/` à la
racine du dépôt) apporte le cœur, les modes `clock`, `weather` et `effects`, les polices et le kit de dessin des
effets ; ce dossier apporte ce qui est propre à cet afficheur, dont **tous** ses écrans (le socle n'en a aucun).

| Dossier | Contenu |
|---|---|
| `devices/` | `zillominee.yaml` : configuration commune à l'appareil et au simulateur (socle, modes `time`, `meteo` et `effects`, écrans, effets, noms vus par Home Assistant) ; `zillominee-esp32.yaml` : le matériel (carte électronique, bande WS2812 en serpentin, rotation, relais d'alimentation, lumière), qui inclut le premier |
| `components/zillominee_screens/` | les écrans dessinés pour 35 × 25, tous obligatoires, sans image : accueil (`splash`), attente de connexion (`waiting`), notification, OTA et flux (`ota_stream`), hors ligne, vues de l'heure (`clock_view`) et de la météo (`weather_icons`) ; enregistrement dans `screens.cpp` |
| `components/zillominee_effects/` | les 10 types d'effets, pour 35 × 25 : `fire` (le feu d'origine), `aquarium`, `sapin`, `snow`, `aliens`, `aurora`, `matrix`, `plasma`, `warp`, `sunset`, déclinés en 21 effets dans `zillominee.yaml` ; outils communs dans `kit.h` ; aucun effet ne vient du socle |

Règles :

- Composants **à plat** (ESPHome ne compile que les fichiers à la racine d'un composant), ajoutés aux registres du
  socle par leur `__init__.py`.
- **Pas de lambdas** dans le YAML : le simulateur et la carte Home Assistant ne pourraient pas les exécuter.
- Les YAML lisent le socle et les composants du projet en `type: local` :

  ```yaml
  external_components:
    - source: { type: local, path: ../../../../components }  # socle, à la racine du dépôt
    - source: { type: local, path: ../components }           # composants de la Zillominee
  ```

- Ne pas compiler ni flasher sans demande explicite. Le composant d'origine de la Zillominee s'appelle aussi
  `zilloscope` : un même YAML ne charge jamais les deux.
