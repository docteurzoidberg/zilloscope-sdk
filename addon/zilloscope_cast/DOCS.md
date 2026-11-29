# Zilloscope Cast

Add-on des afficheurs Zilloscope (Megazillo, Zillominee…) pour Home Assistant, pour **plusieurs afficheurs à la
fois**. Il réunit deux programmes, qui lisent les mêmes options :

- **le relais E1.31** : il reçoit les émetteurs sACN (le service de diffusion, xLights, pixel-cast…) sur un seul
  port, trie les paquets par afficheur d'après leur univers, choisit pour chaque afficheur la source montrée par
  priorité, la renvoie à l'afficheur et sert ses images aux cartes du tableau de bord ;
- **le service de diffusion** : un lecteur multimédia DLNA par afficheur, que Home Assistant découvre seul
  (intégration « DLNA Digital Media Renderer ») ; « Lire sur Zillominee » depuis le navigateur de médias,
  `media_player.play_media` ou une appli de téléphone, pour une vidéo, une image, un GIF, un flux de caméra ou la
  pochette d'un morceau. ffmpeg réduit le média à la taille de l'afficheur et l'envoie en E1.31 au relais.

Un afficheur passe seul en mode stream quand une source émet, et revient à son mode d'avant à la fin.

## Afficheurs

Une entrée par afficheur dans `displays` :

```yaml
displays:
  - name: Megazillo          # nom du lecteur DLNA ; carte : relay: ws://<ha>:8771/ws/megazillo
    target: megazillo.local  # l'afficheur (hôte ou hôte:port) ; plusieurs, séparés par des virgules
    width: 192
    height: 64
    universe: 1              # univers 1 à 73 en entrée du relais
  - name: Zillominee
    target: zillominee.local
    width: 35
    height: 25
    universe: 101            # univers 101 à 106 en entrée du relais
    device_universe: 1       # l'appareil écoute à partir de l'univers 1
    fit: fill                # et ses propres réglages de diffusion
```

| Option d'un afficheur | Défaut | Rôle |
|---|---|---|
| `name` | — | nom du lecteur dans Home Assistant et les applis ; en minuscules, chemin de sa WebSocket (`/ws/<nom>`) |
| `target` | aucune | où le relais renvoie la source montrée (`hôte[:port]`, port 5568 par défaut) |
| `width`, `height` | — | taille de l'afficheur en pixels |
| `universe` | — | premier univers **en entrée du relais** ; chaque afficheur a sa plage (170 pixels par univers), sans chevauchement |
| `device_universe` | `universe` | premier univers des paquets renvoyés : le `e131_universe` de l'appareil |
| `cast` | oui | lecteur DLNA pour cet afficheur |
| `priority`, `fps`, `fit` | ceux du bas | réglages de diffusion propres à l'afficheur |

Deux plages d'univers qui se chevauchent, ou deux afficheurs du même nom : l'add-on refuse de démarrer et le dit
dans son journal.

## Options communes

| Option | Défaut | Rôle |
|---|---|---|
| `listen_port` | 5568 | relais : port UDP d'entrée des émetteurs (le port standard d'E1.31) |
| `multicast` | non | relais : rejoindre aussi les groupes de multidiffusion des univers |
| `ws_port` | 8771 | relais : WebSocket des cartes (`/ws/<nom>`) et `GET /status` |
| `max_fps` | 30 | relais : images par seconde vers les cartes |
| `cast` | oui | lancer les lecteurs DLNA ; coupé, l'add-on n'est que le relais |
| `priority` | 150 | priorité sACN de la diffusion (défaut de la norme : 100) |
| `fps` | 30 | images par seconde de la diffusion |
| `fit` | `fit` | cadrage : `fit` (bandes noires), `fill` (rognée), `stretch` (déformée) |
| `http_port` | 8772 | port TCP du premier lecteur DLNA ; les suivants prennent 8773, 8774… dans l'ordre de la liste |

## Réseau

Réseau de l'hôte : UDP `listen_port` (E1.31), TCP `ws_port` (cartes), TCP `http_port` et suivants, UDP 1900
(DLNA). Chaque lecteur s'annonce au démarrage puis toutes les 10 minutes.

## Construction

Les binaires sont compilés sur le PC (`tools/build_addon.py --bump`, Rust, musl statique, version +1) et rassemblés
avec les fichiers de l'add-on dans `build/addon/zilloscope_cast/`, copié dans le dossier `/addons/` de Home Assistant
(`tools/deploy_addon.py`) ; l'image ajoute ffmpeg (Alpine).
