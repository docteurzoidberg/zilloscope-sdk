# Add-on Home Assistant : Zilloscope Cast

Tout ce qui tourne dans Home Assistant pour les afficheurs, dans un seul add-on à plusieurs afficheurs (un add-on
ne s'installe qu'une fois par Home Assistant). Repris de
« Megazillo Cast » (dossiers `relay/`, `cast/`, `addon/` du dépôt d'origine de Megazillo), généralisé à plusieurs afficheurs
(liste `displays`, une plage d'univers par afficheur, un renderer DLNA par afficheur : `zilloscope_cast/DOCS.md`).

| Dossier | Contenu |
|---|---|
| `relay/` | crate Rust du relais E1.31 : reçoit les émetteurs, arbitre les sources (priorité sACN), renvoie la gagnante à l'afficheur et sert les images aux cartes HA (WebSocket) |
| `cast/` | crate Rust du lecteur DLNA : Home Assistant y diffuse vidéos, images et caméras, lues par ffmpeg et envoyées en E1.31 |
| `zilloscope_cast/` | **l'add-on tel que Home Assistant le lit** : `config.yaml` (liste des afficheurs : nom, cible, taille, univers, ports), `Dockerfile`, `run.sh`, `DOCS.md`, `translations/` ; `tools/build_addon.py` le rassemble avec les binaires compilés dans `build/addon/zilloscope_cast/` |

Les deux crates forment un workspace Cargo dont la racine est ce dossier (`Cargo.toml`, `Cargo.lock`) : les commandes
`cargo` se lancent depuis `addon/` ou depuis une crate, et compilent dans `build/rust/` à la racine du dépôt
(`.cargo/config.toml`). Le relais sert aussi hors
de Home Assistant : test croisé avec le simulateur, cible de `pixel-cast`. Hors de Home Assistant, `ZS_OPTIONS_FILE`
donne aux deux programmes un autre fichier d'options que `/data/options.json`.

Seul `build/addon/zilloscope_cast/` part sur Home Assistant (`tools/deploy_addon.py`) : jamais les sources Rust.
