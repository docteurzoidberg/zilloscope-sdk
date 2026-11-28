---
name: new-display
description: Créer un nouveau projet d'afficheur sur le socle zilloscope (projects/<nom>/) — squelette généré par tools/new_display.py (écrans provisoires pour chaque emplacement, notification, vue d'horloge, effet d'exemple filtrable, YAML partagé, ports du simulateur), puis les étapes jusqu'à Home Assistant : dessiner écrans et effets, YAML du matériel, simulateur, carte, tableau de bord, entrée de l'add-on, cibles pixel-cast. À charger pour « nouvel afficheur », « nouveau projet », une autre taille de matrice, ou pour ajouter un écran, une vue ou un effet à un projet en respectant les règles du socle.
---

# Nouvel afficheur sur le socle

Un afficheur = le socle (`components/zilloscope*`, commun) + un projet (`projects/<nom>/`) qui apporte **tous** ses
écrans, ses vues de modes et ses effets, dessinés pour sa taille. Modèles : `projects/zillominee/` (complet, 35 × 25)
et `tests/esphome/` (`testbed`, minimal, 192 × 64). Règles du socle : `CLAUDE.md` à la racine (pas de lambda dans le
YAML, déterminisme, rien de propre à une résolution dans le socle).

## 1. Squelette

```bash
cd ~/dev/zilloscope-common
python3 tools/new_display.py <nom> --size 64x32 --title "Mon afficheur" --dry-run   # liste, n'écrit rien
python3 tools/new_display.py <nom> --size 64x32 --title "Mon afficheur"
.claude/skills/simulator/scripts/simulator.sh <nom> build      # gen_config --check + WebAssembly
.claude/skills/simulator/scripts/simulator.sh <nom> test mirror 10
.claude/skills/simulator/scripts/simulator.sh <nom> run        # page sur le port choisi par le script
```

`<nom>` : minuscules, chiffres, `_` ; c'est aussi le nom ESPHome, le namespace C++ et le préfixe des types. Le
script refuse un dossier existant et choisit des ports libres (page, API, E1.31) et une adresse MAC propre au
simulateur (HA distingue ses appareils ESPHome par elle ; sans `mac`, un simulateur prend `02:5A:53:00:00:01`) d'après
les autres `*.simulator.json`, mDNS coupé. Vérifié le 2026-11-27 sur un projet jetable 64 × 32 : configuration, compilation
`-Werror`, miroir sans écart, page.

Ce qu'il crée : `esphome/components/<nom>_screens/` (type `<nom>_screen` pour tous les emplacements, avec `label`,
`color`, `duration_ms` ; `<nom>_notification` ; vue `<nom>_clock`), `esphome/components/<nom>_effects/` (effet
`gradient`), `esphome/devices/<nom>.yaml`, `<nom>.simulator.json`, `CLAUDE.md`, `README.md`.

## 2. Écrans, vues, effets

Chaque type s'enregistre deux fois, avec le même nom :

- **Python** (`__init__.py` du composant) : `registry.register_screen(nom, fonction_cpp, sizes=…, slots=…,
  schema=…)`, `register_notification`, `register_view(mode, nom, …)`, `register_effect`. `sizes=registry.exactly(l, h)`
  pour un dessin à une taille ; `slots=("offline",)` pour un écran réservé à un emplacement ; le schéma des options
  donne aussi les contrôles du banc de test (`@registry.option_kind("color")` pour un validateur maison).
- **C++** : la fonction d'enregistrement ajoute la fabrique (`registry.screens().add(nom, …)`,
  `notifications()`, `views<ClockView>()`, `views<WeatherView>()`, `effects()`) ; les options arrivent en texte
  (`param_text`, `param_int`, `param_float`, `param_color`, `params.h`).

Emplacements obligatoires : `splash` (avec `duration_ms() > 0`), `waiting`, `notification`, `ota` (`ctx.progress`,
`ctx.status`), `stream_waiting`, `stream_remote`, `offline` (miroirs seulement). Sans l'un d'eux, la configuration
est refusée.

**Effets** : un couple `<type>.cpp` / `<type>.h` et une fonction `register_<type>` par effet, déclarés par le
`_effect(nom, schéma)` du squelette (`sources=…`, `component=__name__`) avec `FILTER_SOURCE_FILES =
registry.source_filter(__name__)` : l'appareil ne compile que les effets que son YAML nomme, le simulateur tous (banc
de test). Un fichier commun aux effets (comme `kit.h` de la Zillominee) n'est jamais filtré.

**Déterminisme** (le miroir de la carte doit dessiner les mêmes pixels) : dessin fonction du temps donné (pas
d'horloge propre), hasard seulement par le `Rng` reçu, pas de flottant dépendant de la plateforme hors du socle
(`-ffp-contract=off` partout) : ni `std::sin`, `std::cos` ni `std::exp`, mais `fx::isin`, `fx::sin_phase` / `cos_phase`
(une phase entière, par exemple `sin_phase(now_ms, 9425)` pour `sin(now_ms / 1500)`) ou une table écrite en dur. `simulator.sh <nom> test mirror` doit rester à 0 écart.

Composants du projet **non déclarés** dans le YAML : un type inconnu fait importer les composants locaux
(`registry.discover`) et les blocs qui citent des types chargent ceux qui les apportent (`registry.auto_load`). Un
composant d'écrans qui utilise un fichier d'un autre composant le déclare (`AUTO_LOAD = ["<nom>_effects"]`).

Après chaque ajout : `simulator.sh <nom> build` puis `test mirror`, et le banc de test de la page (carte « Test
bench ») pour essayer les options.

## 3. YAML du matériel

Charger le skill `esphome`. Un fichier `esphome/devices/<nom>-<puce>.yaml` inclut le YAML partagé par `packages:`
et fournit l'afficheur d'id `matrix` (taille du bloc `zilloscope:`), l'heure `ha_time`, le Wi-Fi, l'API chiffrée et
l'OTA. Modèle : `projects/zillominee/esphome/devices/zillominee-esp32.yaml` (WS2812, `pixel_mapper`, relais,
lumière). Secrets, mêmes noms pour tous les afficheurs, dans un `secrets.yaml` à côté du fichier (hors git) :
`wifi_ssid`, `wifi_password` et `<nom>_api_key` (`openssl rand -base64 32`, une clé par appareil, reprise par
l'OTA). `esph.sh config` seulement ; **pas de compilation ni de flash sans demande explicite**, jamais de
`secrets.yaml` lu ou créé à côté du vrai projet (copie jetable dans le scratchpad pour essayer).

## 4. Home Assistant (chaque étape visible dans HA : seulement à la demande de l'utilisateur)

1. **Simulateur dans HA** : `"mdns": true` dans `<nom>.simulator.json`, relancer ; HA découvre l'appareil ESPHome
   `<nom>-sim` (« <Nom> Simulator » : entités `*.<nom>_simulator_*`, services `esphome.<nom>_sim_*`), à ajouter
   avec sa clé API.
2. **Module miroir** : skill `card-deploy` (`tools/deploy-card.sh <nom>`).
3. **Tableau de bord** : partir de `projects/zillominee/home-assistant/dashboard.py` (une vue pour l'appareil, une
   pour le simulateur, effets lus dans le YAML), carte :
   ```yaml
   type: custom:zilloscope-card
   device: <Nom du simulateur ou de l'appareil dans HA>
   relay: ws://<ZS_HA_HOST>:8771/ws/<nom de l'afficheur dans l'add-on, en minuscules>
   simulator: [http://<ZS_PC_HOST>:<port de la page>, http://localhost:<port de la page>]   # vue du simulateur
   ```
   (`dashboard.py` lit `ZS_HA_HOST` et `ZS_PC_HOST` dans le `.env` de la racine du dépôt (clés décrites dans `.env.example`), comme celui de la Zillominee ; le
   `dashboard.yaml` produit reste hors git.)
   (`led`, `frame`, `frame_color`, `delay`, `controls` en option ; aspect des LED par défaut : `"led"` du
   `<nom>.simulator.json`). `simulator` met le banc de test du simulateur dans la carte (replié) ; `localhost`
   parce que le navigateur du PC n'atteint pas WSL par l'adresse du PC.
4. **Add-on** : une entrée dans `displays` (skill `cast-addon`, section 5), plage d'univers libre.
5. **pixel-cast** : la cible du simulateur (`--port <e131_port> --size LxH`) et celle du relais, dans le skill
   `pixel-cast`.

## 5. Consigner

Plan du projet (étapes datées) dans `plans/`, hors git, avec une ligne dans `CLAUDE.local.md` ; `README.md` du projet, et une ligne dans le
`README.md` du dépôt. Commit après chaque morceau validé.
