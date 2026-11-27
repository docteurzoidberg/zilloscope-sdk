# Home Assistant : la Zillominee

Ce qui se pose dans Home Assistant pour la Zillominee. Vide pour l'instant ; plan : `PLAN-ZILLOMINEE.md`.

| Fichier | Contenu prévu |
|---|---|
| `dashboard.yaml` | tableau de bord de la Zillominee, à coller dans l'éditeur de configuration brute d'un tableau de bord : la carte de l'afficheur, puis des cartes standard pour ses modes, ses effets, sa luminosité et ses notifications |

Ce qui ne se trouve **pas** ici, car commun à tous les afficheurs et fourni par le socle :

- la carte `custom:zilloscope-card` (`web/card/` du socle, construite dans `build/`), réglée pour la Zillominee par
  ses paramètres (`device:`, style de LED `ws2812`) ; elle charge le module miroir de la Zillominee
  (`/local/zilloscope/zillominee.js`) ;
- l'add-on « Zilloscope Cast » (`addon/` du socle), où la Zillominee est une entrée de la liste des afficheurs
  (relais E1.31, lecteur DLNA `media_player.zillominee`).

L'appareil garde ses noms d'aujourd'hui (`zillominee`, modes `time`, `meteo`, `effects`) : ses entités et ses
services dans Home Assistant ne changent pas.
