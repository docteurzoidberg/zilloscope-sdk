# Scénarios d'arbitrage E1.31

Scénarios communs aux deux versions de l'arbitrage des sources : le code commun du firmware
(`components/zilloscope/e131_arbiter.*`, appareil et simulateur) et le relais (`addon/relay/src/arbiter.rs`).
Les règles sont celles du composant `e131` d'ESPHome avec `arbitrate_sources` (PR esphome/esphome#23329, fusionnée
le 2026-11-27 en `573f036c`, `E131Component::arbitrate_()` ; dossier `upstream/esphome-e131-priority/`), décrites
en tête de `e131_arbiter.h`. Alignées sur la version fusionnée le 2026-11-27 (commits de bdraco : dauphine
chronométrée depuis son dernier paquet, gardée après une passation, perte de source à 2,5 s pile). Chaque version rejoue tous les fichiers `*.txt` de ce dossier.

Format, une instruction par ligne (`#` : commentaire jusqu'à la fin de la ligne) :

| Ligne | Sens |
|---|---|
| `universes <premier> <nombre>` | univers arbitrés (en tête du fichier) |
| `source <nom> <cid>` | une source et son CID (32 chiffres hexadécimaux) |
| `packet <t_ms> <source> <priorité> <univers> <séquence> [terminated] [preview] -> <apply\|take_over\|ignore>` | un paquet reçu à `t_ms` et la décision attendue |
| `shows <t_ms> <univers> <nom\|none>` | la source montrée par l'univers à `t_ms` |
| `live <t_ms> <yes\|no>` | un univers au moins a une source à `t_ms` |

Lancer les tests du code commun, puis ceux du relais :

```bash
tools/run-tests.sh
(cd addon && cargo test)
```

Le relais distingue en plus deux cas que les scénarios notent `ignore` : un paquet d'une source tenue à l'écart
(il en renvoie un par seconde et par univers à l'appareil) et un paquet de fin de la source montrée (il le
renvoie).
