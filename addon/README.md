# Add-on Home Assistant : Zilloscope Cast

Tout ce qui tourne dans Home Assistant pour les afficheurs, dans un seul add-on à plusieurs afficheurs (un add-on
ne s'installe qu'une fois par Home Assistant). Repris de
« Megazillo Cast » (dossiers `relay/`, `cast/`, `addon/` du dépôt d'origine de Megazillo), généralisé à plusieurs afficheurs
(liste `displays`, une plage d'univers par afficheur, un renderer DLNA par afficheur : `zilloscope_cast/DOCS.md`).

| Dossier | Contenu |
|---|---|
| `relay/` | crate Rust du relais E1.31 : reçoit les émetteurs, arbitre les sources (priorité sACN), renvoie la gagnante à l'afficheur et sert les images aux cartes HA (WebSocket) |
| `cast/` | crate Rust du lecteur DLNA : Home Assistant y diffuse vidéos, images et caméras, lues par ffmpeg et envoyées en E1.31 |
| `zilloscope_cast/` | **l'add-on tel que Home Assistant le lit** : `config.yaml` (liste des afficheurs : nom, cible, taille, univers, ports), `Dockerfile`, `run.sh`, `DOCS.md`, `translations/`, et les binaires compilés (`bin/`, ignorés par git) |
| `build.sh`, `install.sh` | relais vers `tools/build_addon.py` (compilation sur le PC : binaires musl statiques, tests, version montée) et `tools/deploy_addon.py` (copie de `zilloscope_cast/` seul dans le dossier `/addons/` de HA, par la méthode de `ZS_HA_COPY`) |

Les deux crates forment un workspace Cargo dont la racine est ce dossier (`Cargo.toml`, `Cargo.lock`, `target/`
ignoré) : les commandes `cargo` se lancent depuis `addon/`. Le relais sert aussi hors
de Home Assistant : test croisé avec le simulateur, cible de `pixel-cast`. Hors de Home Assistant, `ZS_OPTIONS_FILE`
donne aux deux programmes un autre fichier d'options que `/data/options.json`.

Seul `zilloscope_cast/` part sur Home Assistant : jamais les sources Rust ni `target/`.
