---
name: simulator
description: Construire, lancer, arrêter, surveiller et tester les simulateurs des afficheurs zilloscope (Zillominee, testbed 192 × 64, puis Megazillo) — un script unique, sorties résumées, instances détachées qui survivent à la session, ports fixes par afficheur. À charger avant de construire le WebAssembly, de lancer ou relancer un simulateur, de vérifier qu'il tourne ou qu'HA y est connecté, ou de lancer test:mirror et la comparaison appareil / simulateur.
---

# Simulateurs des afficheurs

Un seul code de simulateur (celui du socle) ; chaque afficheur en a une instance : un processus Node qui fait
tourner l'appareil simulé (`build/wasm/<projet>_sim.mjs`), sert la page avec son miroir (`<projet>_web.mjs`) et
répond à l'API native ESPHome. Fonctionnement détaillé : en-têtes de `tools/build-wasm.sh`, `tools/gen_config.py` et `web/simulator/server/project.ts`.

Toujours passer par le script (sorties courtes, journaux complets dans `~/.cache/zilloscope-sim/`) :

```bash
S=~/dev/zilloscope-common/.claude/skills/simulator/scripts/simulator.sh
$S list                                  # afficheurs : ports, mDNS, date de build, instance en marche
$S status                                # instances en marche : état, mode, fps, HA connecté ou non
$S <projet> [sim|web] build              # gen_config --check puis WebAssembly (sim = appareil, web = miroir)
$S <projet> run [--watch] [--mdns|--no-mdns]
$S <projet> stop | restart | status | logs [n]
$S <projet> test [config|native|mirror|all] [secondes]
$S all stop
```

Code de retour 0 = OK ; sinon `FAILED` et les lignes utiles.

## Afficheurs et réglages

- Afficheur = `projects/<projet>/esphome/devices/<projet>.yaml` (YAML partagé, sans matériel), plus `testbed`
  (`tests/esphome/devices/testbed.yaml`, 192 × 64, projet d'essai du socle).
- Réglages du simulateur à côté du YAML, dans `<projet>.simulator.json` : `port`, `api_port`, `mdns`, identité
  (`name`, `friendly_name`, `mac`), valeurs HA de départ (`inputs`), rendu des LED (`led` : `preset` `panel` ou
  `diffuser`, et tout paramètre de `LedLook` dans `web/common/display.ts`). La carte « LED look » de la page
  essaie un rendu en direct et affiche la ligne `"led"` à recopier dans le JSON (relancer l'instance ensuite). Les variables `ZS_PORT`, `ZS_API_PORT`,
  `ZS_MDNS` passent devant.

| Afficheur | Page | API | mDNS |
|---|---|---|---|
| `zillominee` | 8771 | 6055 | oui (`zillominee-sim`, ajouté à HA le 2026-11-27) |
| `testbed` | 8772 | 6056 | non |
| Megazillo (après M2) | 8770 | 6054 | oui |

Un nouvel afficheur reçoit des ports libres dans son `simulator.json`. `run` refuse un port déjà pris.

## Règles

- **mDNS seulement avec l'accord de l'utilisateur** : l'annonce fait découvrir un nouvel appareil par HA. Défaut
  coupé ; `--mdns` ou `"mdns": true` une fois l'accord donné. HA retient le port d'API : ne pas changer celui d'un
  appareil déjà ajouté.
- Instances détachées (`setsid`) : elles survivent à la session Claude. pid et journal dans
  `web/simulator/.state/<projet>/` (avec la clé de chiffrement posée par HA ; ignoré par git). Les arrêter par
  `stop` quand elles ne servent plus, sauf si l'utilisateur les garde.
- `--watch` : l'instance redémarre seule quand `build` refait `<projet>_sim.wasm` ; la page se recharge.
  Après une modification du C++ ou du YAML : `build`, rien d'autre.
- `build` et `test config` comparent les appels `set_screen`, `add_mode`, `add_effect` de l'appareil (`main.cpp`
  généré en mémoire par ESPHome, sans compiler) à ceux du simulateur : un écart = le simulateur ne fait pas ce que
  fait l'appareil, à corriger avant tout.
- `test mirror` rejoue en temps virtuel : `0 / N steps differ` attendu pour chaque mode. C'est la référence.
- Pas de compilation ni de téléversement de firmware ici : skill `esphome`, sur demande explicite seulement.

## Tests et banc d'options (page du simulateur)

Communs à tous les projets, tirés du socle :

- carte **Tests** :
  - `restart` : accueil puis mode ;
  - `restart without time (10 s)` : l'écran d'attente ;
  - `OTA ok` / `OTA error` : une OTA jouée par l'appareil simulé en 8 s, puis OK et redémarrage, ou ERR à 60 % et
    retour au mode. Ses images sont montrées pendant ce temps, car il ne publie rien ;
  - `offline` : l'écran hors ligne du miroir, comme une carte devant un appareil indisponible ;
  - `hide the relayed frames` : en mode stream avec une source, l'écran `stream_remote` du miroir.
- carte **Test bench** : un effet par son type (essayé sous le nom `lab`), un écran par son emplacement ou la vue d'un
  mode, redéfinis avec un type et ses options, sur l'appareil simulé et sur le miroir de la page
  (`sim/lab.h`). Ils restent appliqués après un `restart` ; `back to the YAML` redémarre sans eux. Les formulaires
  viennent du catalogue de `config.json` (`registry.catalog` : types compilés et options décrites depuis leurs
  schémas). Un validateur maison s'y décrit avec `@registry.option_kind("color")` (ou `"text"`, `hint=`). Le même
  banc est dans les cartes HA qui ont l'option `simulator:` (replié sous l'afficheur, `web/common/lab.ts`) : elles
  suivent les définitions appliquées depuis n'importe quelle page ou carte ; les autres cartes ne les connaissent
  pas et ne suivent plus pendant un essai.
- ligne **time** du banc : l'heure affichée par l'appareil simulé (une date et une heure, puis elle avance ;
  `23:59:50` du jour affiché pour voir minuit ; `real time` pour revenir). Seule l'heure affichée bouge, les pas
  gardent l'horloge du PC ; le décalage prend effet 1,5 s plus tard, au même pas sur l'appareil et sur tous les
  miroirs reliés (page, cartes avec `simulator:`), car l'horloge de WSL s'écarte de celle de Windows de quelques
  centaines de ms. Il reste après un `restart`, pas après un redémarrage du serveur.
- ligne **E1.31** du banc : deux sources intégrées au simulateur (`server/e131-source.ts`), sans `pixel-cast` ni
  `stream.ts` : une mire (`grid`, `plasma`, `gradient`, `chase`, `universes`, `solid` et sa couleur) à 30 images/s,
  à une priorité. L'appareil passe seul en mode stream ; la source 1 l'emporte à priorité égale (CID plus petit),
  sinon la plus haute priorité ; `stop` envoie la fin de flux (3 paquets `Stream_Terminated` par univers). Les
  paquets suivent le chemin de l'UDP (même compte rendu `e131:` dans le journal). Les cartes avec `simulator:`
  reçoivent les images du flux par la page du simulateur (pas besoin du relais de HA).
- le banc propose **tous** les types des composants du projet, même ceux que le YAML n'utilise pas
  (`registry.load_available_components`) : le simulateur les compile et les enregistre à part
  (`register_lab_types`, hors configuration et empreinte). L'appareil, lui, ne compile que les types que son YAML
  déclare : un type déclaré avec `sources=` et `component=__name__`, dans un composant qui pose
  `FILTER_SOURCE_FILES = registry.source_filter(__name__)`, n'envoie ses fichiers à la compilation que s'il sert
  (exemple : `zillominee_effects`, une fonction `register_<type>` par effet).
- un composant qui apporte des types ne se déclare pas dans le YAML : un type inconnu fait importer les composants
  externes locaux (`registry.discover`), et `zilloscope`, `zilloscope_mode` et `zilloscope_effects` chargent ceux
  des types choisis (`AUTO_LOAD = registry.auto_load(...)`).

## Carte HA

`cd web && npm run card` construit la carte et rassemble les modules miroirs dans `build/card/`
(`zilloscope-card.js`, `<projet>.js`, jamais `testbed`). Ce dossier se copie dans `/config/www/zilloscope/` de HA
(partage Samba `config`). Après un changement du YAML **ou du code C++ qui dessine** (composants du socle et du
projet, hors liaisons `*_esphome.*`), recopier `<projet>.js` : sinon la carte signale un module « built from another
configuration or code ». L'empreinte couvre les deux depuis le 2026-11-27 (`registry.code_digest`, condensé des
sources, champ `code` de `config.json`) : un module recompilé change donc d'adresse (`?v=<empreinte>`) et le cache
du navigateur ne le masque plus.

## Pièges

- Carte qui signale encore « built from another configuration or code » après la copie de `<projet>.js` : le
  navigateur garde l'ancien module sous la même adresse (`?v=<empreinte de l'appareil>`, cache de 31 jours) s'il l'a
  chargé avant la copie, l'appareil redémarré avec la nouvelle empreinte. Le recharger une fois sans cache
  (`fetch(url, {cache: 'reload'})` dans la page, ou Ctrl+F5). Seul `sim/mirror/mirror.cpp` (la colle du module,
  absente de l'appareil) échappe à l'empreinte : après une retouche de ce seul fichier, même rechargement.
- Écarts transitoires `mirror ≠ device` dans la page au changement de mode : décalage d'horloge entre WSL et
  Windows (430 à 760 ms), pas un défaut du miroir si `test mirror` est à 0. Correction prévue en S3.
- `status` sans ligne d'état : la WebSocket de la page ne répond pas (instance qui démarre ou bloquée) → `logs`.
- `port … taken by pid …` : une instance lancée hors du script (ou un autre projet) ; l'arrêter d'abord.
- Le Python d'ESPHome sert à `gen_config` : `~/esphome/venv/bin/python` (ou `ESPHOME_PYTHON`).
