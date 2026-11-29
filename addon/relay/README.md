# Relais E1.31

Proxy E1.31 (sACN) placé devant l'afficheur. Les émetteurs (outil de stream, xLights, agents) visent le relais ;
lui renvoie les paquets à l'appareil et sert les images aux cartes Home Assistant, qui ne peuvent pas recevoir
d'UDP. Il tourne dans l'add-on Home Assistant « Zilloscope Cast » (`../zilloscope_cast/`).
Écrit en Rust (binaire statique, réécrit le 2026-11-26 depuis une première version TypeScript,
mêmes réglages et même sortie) ; il arbitre les sources comme l'appareil.

```mermaid
flowchart LR
  SRC["émetteurs"] -->|"E1.31, UDP 5568"| RELAY["relais"]
  RELAY -->|"E1.31 unicast"| DEV["appareil (ou simulateur)"]
  RELAY -->|"WebSocket /ws, images"| CARD["cartes HA (relay:)"]
```

- **Entrée** : UDP 5568, en unicast, et en multidiffusion si l'option `multicast` est activée, pour tous les
  afficheurs à la fois. Chaque afficheur a sa plage d'univers à partir de son `universe` (170 pixels par univers :
  73 univers pour 192 × 64, 6 pour 35 × 25) ; le relais trie les paquets par afficheur et ignore les autres.
- **Arbitrage** : univers par univers, une seule source par afficheur, avec les règles de l'appareil
  (`src/arbiter.rs`, reprises de `components/zilloscope/e131_arbiter.h` du socle) : la plus haute priorité gagne, à
  priorité égale le plus petit CID ; `Stream_Terminated` retire la source tout de suite, 2,5 s sans paquet aussi ; à
  son départ, la meilleure source qu'elle tenait à l'écart reprend la main (règles du composant `e131` d'ESPHome
  fusionné, `arbitrate_sources`) ; paquets `Preview_Data`, priorités au-delà de 200 et paquets hors séquence
  ignorés. Les deux versions rejouent les mêmes scénarios (`tests/e131-arbitration/`).
- **Sortie vers l'appareil** : les paquets de la source montrée sont renvoyés en unicast aux cibles de l'afficheur
  (`target`), renumérotés à partir de son `device_universe`, ses paquets de fin compris (l'appareil rend la main
  tout de suite, lui aussi). Des sources tenues à l'écart, un paquet par seconde et par univers seulement :
  l'appareil connaît ainsi la source qui reprendra la main et reste en mode stream pendant la passation. L'appareil
  n'a pas besoin de rejoindre les groupes de multidiffusion de ses univers.
- **Sortie vers les cartes** : `ws://<hôte>:8771/ws/<afficheur>` (son nom en minuscules ; `/ws` seul : le premier
  afficheur), une image RGB brute (largeur × hauteur × 3 octets) à chaque changement, au plus `max_fps` par seconde.
  Un message JSON `{"t":"relay","width":…,"height":…,"active":…}` arrive à la connexion et à chaque début ou fin de
  flux : le flux est actif tant qu'une source est montrée, ou qu'une source tenue à l'écart émet encore.
- **État** : `GET /status` : paquets étrangers (`ignored` : pas de l'E1.31, ou hors des univers des afficheurs) ;
  par afficheur, paquets montrés (`packets`), renvoyés (`forwarded`), écartés par l'arbitrage (`kept_out`), débits,
  sources (CID, adresse, nom, priorité, `shown`), cibles, cartes connectées.
- **Placement des pixels** : il suit les mêmes règles que le firmware (`src/e131.rs`, d'après
  `components/zilloscope/e131.h` du socle).

## Avec ou sans relais

Le relais n'est pas nécessaire pour streamer : l'appareil reçoit l'E1.31 lui-même (son propre récepteur, UDP 5568,
unicast, avec le même arbitrage), et ne fait aucune différence entre un paquet venu du relais et un paquet venu d'une source. Le relais
sert à **montrer** le flux dans les cartes Home Assistant.

```figure
{strong:Sans relais}  (la carte ne voit pas les images)

  source E1.31 ──UDP 5568──► {accent:Megazillo} (panneaux)
  carte HA : écran « E1.31 STREAM / LIVE ON THE DEVICE »

{strong:Avec relais}  (la carte voit le flux)

  source E1.31 ──UDP──► {accent:relais} ──UDP 5568──► {accent:Megazillo}
                           │
                           └──WebSocket /ws──► carte(s) HA
```

| | Sans relais | Avec relais |
|---|---|---|
| Cible de la source | IP de l'appareil, port 5568 | IP du relais, qui renvoie à l'appareil (`targets`) |
| Panneaux | flux affiché | flux affiché |
| Carte HA | « LIVE ON THE DEVICE » | les images du flux |
| Sans source | « WAITING FOR SOURCE » partout | « WAITING FOR SOURCE » partout |

Dans les deux cas, l'appareil passe seul en mode stream dès les premières images, et revient au mode d'avant à la
fin du flux (`start_stream` tient le mode stream, `stop_stream` le quitte). Streamer
directement vers l'appareil :

```bash
cd web && npx tsx simulator/tools/stream.ts pattern plasma --host <ip-du-megazillo>
```

Troisième voie, la **multidiffusion** : la source envoie aux groupes des univers (`239.255.<hi>.<lo>`), et l'appareil
comme le relais (`multicast: true`) les écoutent sans renvoi. L'appareil est en unicast (`method: unicast` dans
`projects/megazillo/esphome/devices/megazillo.yaml`) : en multidiffusion il rejoindrait 73 groupes, à vérifier contre la limite de la
pile réseau de l'ESP32 (lwIP).

## Réglages

Ils viennent de `/data/options.json` (options de l'add-on ; `ZS_OPTIONS_FILE` pour un autre fichier), puis des
variables d'environnement `ZS_RELAY_<NOM>`. Les afficheurs sont la liste `displays`, décrite avec ses options dans
`../zilloscope_cast/DOCS.md` (`name`, `target`, `width`, `height`, `universe`, `device_universe`). Les autres options
sont communes :

| Option | Défaut | Rôle |
|---|---|---|
| `listen_port` | 5568 | port UDP d'entrée |
| `multicast` | false | rejoindre aussi le groupe de chaque univers |
| `ws_port` | 8771 | WebSocket et `/status` |
| `max_fps` | 30 | images envoyées aux cartes, au plus |

Sans `displays`, un seul afficheur nommé `display`, réglé par `targets`, `universe`, `width` et `height` au premier
niveau (défauts : aucune cible, 1, 192, 64) : la forme des essais et des variables d'environnement.

## Construire et essayer

Depuis la racine du dépôt :

```bash
(cd addon/relay && cargo test)             # décodage, placement, réglages, arbitrage (tests/e131-arbitration/)
(cd addon/relay && cargo build --release)  # build/rust/release/zilloscope-relay (≈ 0,9 Mo)
```

Lancer le binaire en local, devant le simulateur (qui écoute le port 5568 du PC), puis lui envoyer un flux avec
[pixel-cast](https://github.com/docteurzoidberg/pixel-cast) :

```bash
ZS_RELAY_LISTEN_PORT=15568 ZS_RELAY_TARGETS=127.0.0.1:5568 build/rust/release/zilloscope-relay
pixel-cast --host 127.0.0.1 --port 15568 --size 192x64 --duration 10s pattern plasma
curl -s localhost:8771/status
```

## Add-on Home Assistant

Le relais tourne dans l'add-on « Zilloscope Cast » (`../zilloscope_cast/`, `DOCS.md`), avec le service de diffusion : binaire
statique compilé sur le PC et rassemblé avec l'add-on dans `build/addon/zilloscope_cast/` (`tools/build_addon.py`),
copié dans le dossier `/addons/` de HA (`tools/deploy_addon.py`). Ses
options : `../zilloscope_cast/DOCS.md` (liste `displays`, une plage d'univers et une cible par afficheur). Réseau de
l'hôte (`host_network`) : l'UDP 5568 et le port des cartes (8771) sont ceux de l'hôte HA, sans redirection ; la
multidiffusion marche si l'option est activée.

- **Carte** : `relay: ws://homeassistant.local:8771/ws/<afficheur>` (l'adresse du HA, le nom de l'afficheur en minuscules). Une page HA servie en HTTPS refuse un `ws://`
  (contenu mixte) : passer par l'adresse HTTP locale, ou attendre une entrée par Ingress.
- **Journal** : avec `ZS_LOG_TAG=relay` (posé par l'add-on), chaque ligne porte `[relay]` après l'heure.
- Le relais refuse de démarrer si `/data/options.json` existe mais ne se lit pas.
