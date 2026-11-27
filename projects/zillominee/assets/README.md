# Ressources graphiques : la Zillominee

Les **sources** des images et des polices propres à la Zillominee, dessinées pour 35 × 25. Vide pour l'instant ;
plan : `PLAN-ZILLOMINEE.md` (étape Z2).

| Contenu prévu | Origine |
|---|---|
| GIF d'accueil (`splash1.gif`), de démarrage (`boot-aliens.gif`) et de sapins | `img/zillominee/` du dossier `esphome/` du HA (partage Samba `config`), lus sans rien y modifier |
| GIF de météo : soleil, pluie, nuages, brouillard | `img/zilloscope/meteo/` du même dossier |
| Sources Aseprite de ces images | idem |
| Polices propres à la Zillominee, s'il y en a | les polices communes (8-bit-hud, pixelmix, Press Start) sont dans `assets/fonts/` du socle |

Les outils du socle (`tools/make_image.py`, `tools/make_font.py`) convertissent ces sources en tableaux C, rangés
dans le composant qui s'en sert (`../esphome/components/zillominee_screens/` ou `zillominee_effects/`) et commités :
ESPHome compile ainsi sans lancer les outils. Une source modifiée se reconvertit ; un en-tête généré ne se modifie
jamais à la main.
