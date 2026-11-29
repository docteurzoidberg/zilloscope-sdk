# Zilloscope cast

Service qui fait de l'afficheur une destination de diffusion pour Home Assistant (renderer DLNA, décodage par
ffmpeg) et qui envoie les images en E1.31 au relais, ou à l'appareil sans relais, comme n'importe quel émetteur.
Aucun appel à HA ni à l'API de l'appareil : l'appareil passe seul en mode stream.

Écrit en Rust, indépendant du relais (pas de crate partagée) : l'émetteur E1.31, le lecteur ffmpeg et le renderer
DLNA. Il tourne avec le relais dans l'add-on « Zilloscope Cast » (`../zilloscope_cast/`, `DOCS.md`), un renderer par
afficheur : binaire statique compilé sur le PC (`tools/build_addon.py`), ffmpeg 6.1.2 d'Alpine 3.22 dans l'image ;
journal marqué `[cast]` (`ZS_LOG_TAG`).

## Émetteur E1.31

- **Paquets** : E1.31-2025, tableau 4-1 (`src/e131.rs`). Les pixels de l'afficheur sur des univers de 170 LED RGB à
  partir de `universe`, index = y × largeur + x, comme le récepteur de l'appareil ; le dernier univers porte le reste
  (pour 192 × 64 : 73 univers, 48 LED dans le dernier). Nom de source « Zilloscope cast », priorité `priority` (150 par
  défaut, 200 au plus), un compteur de séquence par univers.
- **CID** : tiré au premier lancement et gardé dans `data_dir/cid` (`/data` dans l'add-on,
  `~/.local/share/zilloscope-cast` sinon) : le relais et l'appareil reconnaissent la même source d'un lancement à
  l'autre.
- **Image fixe, pause** : une image nouvelle part trois fois (une par période d'image), puis une fois par seconde
  tant qu'elle ne change pas (§6.6.2), sous le délai de 2,5 s des récepteurs : un paquet par univers et par seconde
  pour une image fixe.
- **Fin** : trois paquets `Stream_Terminated` par univers, avec les dernières valeurs (§6.2.6) : l'appareil et le
  relais rendent la main tout de suite.
- **Erreurs d'envoi** : comptées, la première écrite au journal ; un réseau qui tombe un moment n'arrête pas le flux.
- **Images identiques** : une image égale à la précédente compte comme inchangée (une scène fixe d'une vidéo coûte
  ce que coûte une image fixe).

## Lecteur ffmpeg

`src/player.rs` : ffprobe dit ce qu'est le média, ffmpeg le décode, le met à la taille de l'afficheur selon `fit`,
le rééchantillonne à `fps` et écrit du RGB brut sur sa sortie, lue image par image.

| Média | Reconnu par ffprobe | Lecture |
|---|---|---|
| vidéo (fichier, HTTP, HLS) | flux vidéo | à vitesse réelle jusqu'à la fin ; reprise à une position (`-ss`) si la durée est connue |
| GIF animé | format `gif`, plus d'une image | en boucle |
| image (PNG, JPEG, GIF d'une image) | format `image2` ou `*_pipe`, GIF d'une image | une image, tenue jusqu'à l'arrêt |
| audio avec pochette | flux vidéo `attached_pic` | la pochette, pendant la durée de l'audio |
| audio sans pochette | aucun flux vidéo | la pochette des métadonnées DLNA (`upnp:albumArtURI`), pendant la durée de l'audio ; sans elle, erreur « nothing to show » |

- **Cadence** : tenue par le service, pas par `-re`. Depuis ffmpeg 6.1, `-re` envoie d'un coup les 0,5 premières
  secondes (`-readrate_initial_burst`) : une rafale d'images et un saut à l'écran. ffmpeg attend sur le tuyau plein ;
  chaque image part à son heure, et une source en retard (réseau) repart de là où elle en est, sans rattrapage.
- **Cadrage** : `fit` (tout le média, bandes noires), `fill` (tout l'afficheur, rogné), `stretch` (déformé) ;
  réduction `area`.
- **Position** : début + images lues / `fps` ; durée par ffprobe. Réseau : 10 s sans données font échouer la
  lecture (`-rw_timeout`), 15 s pour ffprobe.
- **Erreurs** : la dernière ligne d'erreur de ffmpeg ou de ffprobe est rendue telle quelle, au journal et dans l'état
  DLNA (`TransportStatus` `ERROR_OCCURRED`).
- **Lecture interrompue** : une commande peut tomber au milieu d'une image ; la lecture d'une image est reprise là
  où elle en était (lecture sûre à l'annulation), sans décalage du flux.

## Renderer DLNA

`zilloscope-cast serve` : un UPnP MediaRenderer:1 écrit pour ce service (aucune crate de renderer ne gère les
abonnements aux événements) ; HTTP par axum sur `http_port`, comme le relais.

| Partie | Fichier | Rôle |
|---|---|---|
| découverte | `src/ssdp.rs` | groupe 239.255.255.250:1900 : `NOTIFY ssdp:alive` au départ puis toutes les 10 min (`max-age` 1800), `byebye` à l'arrêt ; réponse aux `M-SEARCH` avec l'adresse de l'interface qui joint le demandeur |
| descriptions | `src/description.rs` | appareil (`/description.xml`, UDN = `uuid:` + CID), et les trois services, réduits aux actions tenues |
| commandes | `src/renderer.rs` | actions SOAP → réponse et commande pour le moteur (sans réseau, testé à part) |
| moteur | `src/engine.rs` | tâche qui joue un média à la fois : lecture, pause, reprise, seek, stop ; état publié |
| événements | `src/gena.rs`, `src/dmr.rs` | `SUBSCRIBE`, renouvellement, `UNSUBSCRIBE` ; `LastChange` d'AVTransport et de RenderingControl à chaque changement ; une tâche d'envoi par abonnement |

| Action | Effet |
|---|---|
| `SetAVTransportURI` | retient l'URL et les métadonnées DIDL-Lite (titre, pochette) ; arrête le média en cours |
| `Play` | lance la lecture (état `TRANSITIONING` le temps de ffprobe), ou reprend après une pause |
| `Pause` | arrête ffmpeg et tient la dernière image ; pas pour une image fixe |
| `Seek` (`REL_TIME`) | relance ffmpeg à la position ; vidéo de durée connue seulement |
| `Stop`, fin du média | fin du flux (`Stream_Terminated`), état `STOPPED` |
| `GetVolume`, `SetVolume`, `GetMute`, `SetMute` | valeur retenue et rendue, rien d'autre (pas de son) |

- **Ce que HA propose** : l'intégration `dlna_dmr` déduit ses boutons de la description (ni suivant, ni précédent, ni
  préréglages, ni lecture aléatoire) et de `CurrentTransportActions` selon l'état : `Play,Stop` à l'arrêt,
  `Pause,Stop,Seek` en lecture d'une vidéo, `Stop` pour une image. Jamais vide : `async_upnp_client` comprend une
  liste vide comme « tout ».
- **Formats annoncés** (`GetProtocolInfo`) : 20 types listés un à un (vidéo, HLS, images, audio pour la pochette) ;
  le navigateur de médias de HA ne garde que les types annoncés exactement, sans joker.
- **Positions** : jamais envoyées par événement (la norme les exclut) ; HA les demande (`GetPositionInfo`).
- **Journal** : une ligne par commande (média, lecture, pause, seek, stop), pas pour les interrogations régulières ;
  les URL y sont écrites sans leur requête, où HA met sa signature (`authSig`, valable 24 h).
- **Média servi** : ffmpeg lit l'URL donnée ; un MP4 dont l'index est à la fin demande un serveur qui accepte les
  requêtes `Range` (c'est le cas de HA ; pas de `python -m http.server`).

## Réglages

`/data/options.json` (options de l'add-on), puis variables `ZS_CAST_<NOM>` ; une valeur vide est ignorée.

Dans l'add-on, les afficheurs sont la liste `displays` (`../zilloscope_cast/DOCS.md`) : un renderer par afficheur,
chacun dans son propre processus (`ZS_CAST_DISPLAY` : 0, 1…), qui diffuse vers le relais de l'add-on
(`127.0.0.1:listen_port`) sur les univers d'entrée de son afficheur, sur le port `http_port` + son rang, et garde son
CID dans `data_dir/<nom>`. Hors de l'add-on, un seul renderer, réglé ainsi :

| Option | Défaut | Rôle |
|---|---|---|
| `name` | Zilloscope | nom affiché dans HA et les applis (`friendlyName` du renderer) |
| `target` | aucune | `hôte[:port]` : le relais, ou l'appareil sans relais (port 5568 par défaut) |
| `universe`, `width`, `height` | 1, 192, 64 | comme le relais et le récepteur de l'appareil |
| `priority` | 150 | priorité sACN (défaut de la norme : 100) |
| `fps` | 30 | images par seconde |
| `fit` | `fit` | cadrage : `fit`, `fill` ou `stretch` |
| `http_port` | 8772 | renderer : descriptions, commandes et événements (SSDP reste sur l'UDP 1900) |
| `data_dir` | `/data` ou `~/.local/share/zilloscope-cast` | où garder le CID (variable seulement) |

## Construire et essayer

Depuis la racine du dépôt :

```bash
(cd addon/cast && cargo test)             # 36 tests : paquets, CID, réglages, XML, SOAP, SSDP, événements,
                                          # moteur et ffmpeg réel
(cd addon/cast && cargo build --release)  # build/rust/release/zilloscope-cast (≈ 1,1 Mo)
```

ffmpeg et ffprobe doivent être dans le `PATH`.

`still` envoie une image fixe jusqu'à `--duration` (secondes) ou Ctrl+C, puis termine le flux. Sans fichier, une
mire : bordure blanche, coins rouge (haut gauche), vert (haut droite), bleu (bas gauche), teintes de gauche à droite.
Le fichier est du RGB brut de la taille de l'afficheur, que ffmpeg sait produire :

```bash
ffmpeg -i picture.png -vf scale=192:64 -frames:v 1 -f rawvideo -pix_fmt rgb24 picture.rgb
build/rust/release/zilloscope-cast still picture.rgb --target 127.0.0.1 --duration 10       # simulateur
build/rust/release/zilloscope-cast still --target homeassistant.local --priority 150         # relais de HA
```

`play` lit un fichier ou une URL comme le fera le renderer : une vidéo jusqu'à sa fin, un GIF en boucle, une image
tenue, une pochette le temps de l'audio ; `--fit`, `--start` (secondes, vidéo), `--duration`.

```bash
build/rust/release/zilloscope-cast play video.mp4 --target 127.0.0.1
build/rust/release/zilloscope-cast play http://camera/stream.m3u8 --target homeassistant.local --fit fill
build/rust/release/zilloscope-cast play aliens.gif --target 127.0.0.1 --duration 30
```

`serve` lance le renderer jusqu'à Ctrl+C ou SIGTERM ; il apparaît sur le réseau sous le nom `--name` :

```bash
build/rust/release/zilloscope-cast serve --target 127.0.0.1 --name Megazillo
```

`tests/dlna_dmr_check.py` l'essaie comme l'intégration `dlna_dmr` de HA, avec sa bibliothèque à la version que HA
épingle : découverte SSDP, abonnements, puis vidéo (lecture, pause, seek pendant la pause, reprise, fin), image,
son avec pochette dans les métadonnées, son sans pochette, volume ; 27 contrôles.

```bash
python3 -m venv /tmp/upnp && /tmp/upnp/bin/pip install async-upnp-client==0.49.0
/tmp/upnp/bin/python addon/cast/tests/dlna_dmr_check.py      # renderer lancé à côté ; code 0 si tout passe
```

Codes de sortie : 0 fin normale (Ctrl+C et SIGTERM compris), 2 usage ou réglages, 3 fichier ou média illisible,
4 réseau, 5 ffmpeg absent ou en échec.
