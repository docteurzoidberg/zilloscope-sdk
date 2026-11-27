# Scénarios d'arbitrage E1.31

Scénarios communs aux deux versions de l'arbitrage des sources : le code commun du firmware
(`firmware/components/megazillo/e131_arbiter.*`, appareil et simulateur) et le relais (`relay/src/arbiter.rs`).
Les règles sont celles de la PR ESPHome esphome/esphome#23329 (`esphome-pr/e131-arbitrate-sources/`), décrites en
tête de `e131_arbiter.h`. Chaque version rejoue tous les fichiers `*.txt` de ce dossier.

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
firmware/tools/run-tests.sh
(cd relay && cargo test)
```

Le relais distingue en plus deux cas que les scénarios notent `ignore` : un paquet d'une source tenue à l'écart
(il en renvoie un par seconde et par univers à l'appareil) et un paquet de fin de la source montrée (il le
renvoie).
