# Zilloscope common

Dépôt unique des afficheurs Zillo : le **socle** commun (firmware ESPHome, simulateur WebAssembly, carte Home
Assistant, relais E1.31, diffusion DLNA, add-on HA, outils et skills) et les **projets** d'afficheurs qui s'en
servent, chacun avec ses écrans, ses animations, son YAML et son matériel.

Noms :

- **Zilloscope** : le nom générique, celui de la famille d'afficheurs et du socle commun (préfixe `zilloscope` dans
  le code, carte `zilloscope-card`). Ce n'est pas un afficheur.
- **Zillominee** : la version 35 × 25 (WS2812, ESP32), un projet d'afficheur (`projects/zillominee/`).
- **Megazillo** : la version 192 × 64 (HUB75, ESP32-S3), un autre projet.

Disposition :

```
components/        socle ESPHome : cœur, modes (clock, weather, effects), polices, effets graphiques, liaison
sim/  web/         simulateur (WebAssembly + serveur Node), page, carte HA, miroir
tools/             outils en Python : vérification du poste, compilation, simulateurs, tests, polices, nouvel
                   afficheur, copie de la carte et de l'add-on vers HA, /setup
addon/             add-on Home Assistant « Zilloscope Cast » : relais E1.31 et diffusion DLNA, plusieurs afficheurs
tests/             tests natifs, tests des outils (tools/), afficheur de test du socle (testbed, 192 x 64)
docker/            l'image des outils de compilation, au choix de /setup (ZS_TOOLCHAIN=docker)
docs/              documents communs : normes (standards/e131/)
.claude/           skill /setup, et les gabarits des skills qu'il produit pour chaque poste (setup/templates/)
projects/
  zillominee/      35 x 25, WS2812
  megazillo/       192 x 64, HUB75 (repris du dépôt d'origine de Megazillo, qui garde le matériel)
build/             tout ce qui est compilé ou produit (hors git) : WebAssembly, carte, add-on, firmware, tableaux
```

Vérifier le poste : `tools/doctor.py`. Tests : `tools/run_tests.py` (outils et tests natifs), `npm run test:mirror`
dans `web/` (miroirs), `cargo test` dans `addon/` (relais et diffusion).

Avec Claude Code : `/setup` la première fois ; il produit, selon le poste, les skills suivants.

| Skill | Rôle |
|---|---|
| `simulator` | construire, lancer, tester les simulateurs (`tools/simulator.py`) |
| `card-deploy` | copier la carte et les modules miroirs sur HA (`tools/deploy_card.py`) |
| `cast-addon` | compiler et redéployer l'add-on, ajouter un afficheur à ses options |
| `new-display` | créer un projet d'afficheur (`tools/new_display.py`) et le mener jusqu'à HA |

Réglages de l'installation (adresses du HA et du PC, partage Samba du HA) : copier `.env.example` en `.env`, hors
git, et y mettre ses valeurs.

Documentation (guides utilisateur et développeur, en anglais et en français) : dans le dépôt à part
`zilloscope-docs`, à placer à côté de celui-ci.

Outil lié : [pixel-cast](https://github.com/docteurzoidberg/pixel-cast), qui envoie des mires, des images, des GIF
et des vidéos en E1.31 (sACN), pour essayer les simulateurs, le relais et les afficheurs.

Préfixe du socle dans le code : `zilloscope` (`namespace zilloscope`, bloc YAML `zilloscope:`, composants
`zilloscope_*`, carte `custom:zilloscope-card`).

Langue : code, identifiants, commentaires, noms de fichiers et messages de commit en anglais ; documents en
français.

## Licence

[MIT](LICENSE), sauf les polices de `assets/fonts/` et leurs conversions dans `components/zilloscope_fonts/`, qui
gardent chacune leur licence (voir `assets/fonts/README.md`) : SIL OFL 1.1 pour Press Start 2P et
8-bit HUD, Creative Commons BY-NC-ND 3.0 (usage non commercial) pour pixelmix.
