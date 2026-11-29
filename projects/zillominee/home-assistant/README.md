# Home Assistant : la Zillominee

Ce qui se pose dans Home Assistant pour la Zillominee. Vide pour l'instant.

| Fichier | Contenu prévu |
|---|---|
| `dashboard.py` | écrit `build/dashboards/zillominee.yaml` à la racine du dépôt (ou du JSON avec `--json`) : le tableau « Zillominee », sur le modèle de celui de Megazillo, avec un onglet pour l'appareil puis un pour le simulateur, tirés du même gabarit ; les effets viennent de `esphome/devices/zillominee.yaml`, les adresses du HA et du PC du `.env` de la racine (voir `.env.example`) |
| `build/dashboards/zillominee.yaml` | le tableau produit, à coller dans l'éditeur de configuration brute (ou enregistré par `lovelace/config/save`) : ne pas le modifier à la main ; hors git, car il contient les adresses du `.env` |

Ce qui ne se trouve **pas** ici, car commun à tous les afficheurs et fourni par le socle :

- la carte `custom:zilloscope-card` (`web/card/` du socle, construite dans `build/`), réglée pour la Zillominee par
  ses paramètres (`device:`, style de LED `ws2812`) ; elle charge le module miroir de la Zillominee
  (`/local/zilloscope/zillominee.js`) ;
- l'add-on « Zilloscope Cast » (`addon/` du socle), où la Zillominee est une entrée de la liste des afficheurs
  (relais E1.31, lecteur DLNA `media_player.zillominee`).

Rien n'est gardé du firmware d'origine (décision du 2026-11-27) : l'appareil revient dans Home Assistant comme un
nouvel appareil, avec les noms d'entités du simulateur sous le nom `Zillominee` (`sensor.zillominee_mode`, …, comme
`sensor.zillominee_simulator_mode`) ; son nom ESPHome reste `zillominee` (services `esphome.zillominee_*`) et ses
modes `time`, `meteo`, `effects`.
