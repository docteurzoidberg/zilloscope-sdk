# ESPHome : la Zillominee

Tout ce que compile ESPHome pour la Zillominee (35 × 25, WS2812, ESP32 sans PSRAM). Le socle (`components/` à la
racine du dépôt) apporte le cœur, les modes `clock` et `weather`, le kit d'effets et le lecteur d'animations
d'images ; ce dossier apporte ce qui est propre à cet afficheur, dont **tous** ses écrans (le socle n'en a aucun).
Plan : `PLAN-ZILLOMINEE.md`. Vide pour l'instant.

| Dossier | Contenu prévu |
|---|---|
| `devices/` | `zillominee.yaml` : configuration commune à l'appareil et au simulateur (socle, modes, écrans, effets, noms vus par Home Assistant) ; `zillominee-esp32.yaml` : le matériel (carte électronique, bande WS2812 en serpentin, rotation, relais d'alimentation, lumière), qui inclut le premier |
| `components/zillominee_screens/` | les écrans dessinés pour 35 × 25, tous obligatoires : démarrage, accueil, notification, OTA, attente du cast, flux sur l'appareil, hors ligne, vues des modes `clock` et `weather` ; images converties depuis `../assets/` |
| `components/zillominee_effects/` | tous les effets de la Zillominee, pour 35 × 25 : feu, bulles, `matrix`, `snow` avec le Père Noël et ses rennes (repris des effets C++ d'origine) ; aucun effet ne vient du socle |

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
