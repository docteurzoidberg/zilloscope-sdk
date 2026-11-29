# Zilloscope common : consignes pour Claude

Dépôt unique des afficheurs Zillo : le **socle** à la racine (tout sauf l'affichage lié à la résolution), les
**projets** d'afficheurs dans `projects/<nom>/` (écrans, animations, YAML, matériel, documents). Plans et
études : hors git, voir `CLAUDE.local.md`. Adresses de l'installation (HA, PC) : `.env`, clés dans `.env.example`. Chaque projet a son propre `CLAUDE.md`.

## Noms

- **Zilloscope** : le nom générique, celui de la famille d'afficheurs et du socle commun (préfixe `zilloscope` dans
  le code, carte `zilloscope-card`). Ce n'est pas un afficheur.
- **Zillominee** : la version 35 × 25 (WS2812, ESP32), un projet d'afficheur (`projects/zillominee/`).
- **Megazillo** : la version 192 × 64 (HUB75, ESP32-S3), un autre projet.

## Langue

- Code, identifiants, commentaires, noms de fichiers et de dossiers, scripts, YAML, messages de commit : **anglais**.
- Documents (`*.md`) et échanges : **français**.
- Exception : le skill `setup` (`.claude/skills/setup/`) et les gabarits de skills (`.claude/setup/templates/`) sont
  en **anglais**, pour tout utilisateur ; la langue des échanges est un choix de `/setup`.

## Première fois

- `/setup` : relevé du poste, quelques questions, puis `.env`, un bloc géré dans `CLAUDE.local.md` et les skills
  utilisables ici, produits d'après `.claude/setup/templates/` (hors git). `/setup check` quand un skill échoue sur
  le poste ; `/setup` de nouveau après un `git pull` qui change un gabarit.

## Règles du socle

- Préfixe du socle : `zilloscope` (`namespace zilloscope`, bloc YAML `zilloscope:`, composants `zilloscope_*`).
- Code commun en C++17 **sans dépendance de plateforme** (ni ESPHome, ni ESP-IDF, ni Emscripten) ; la liaison
  ESPHome est dans les fichiers `*_esphome.*`, exclus de la compilation WebAssembly.
- Composants ESPHome **à plat** : ESPHome ne compile que les fichiers à la racine d'un composant.
- **Pas de lambdas** dans le YAML : le simulateur et le miroir ne pourraient pas les exécuter.
- **Déterminisme** : pas d'affichage de 33 ms, numérotés depuis l'epoch ; hasard seulement par le `Rng` donné à chaque scène ;
  l'appareil, le simulateur et le miroir de la carte dessinent les mêmes pixels au même pas.
- Rien de propre à une résolution dans le socle : les écrans et les animations dessinés pour une taille vont dans
  leur projet. Le socle ne fournit aucun écran : chaque projet les implémente tous, sinon sa configuration est
  refusée (décision du 2026-11-27).
- Ne pas compiler ni flasher de firmware sans demande explicite. Firmware : `tools/toolchain.py run esphome config`
  ou `compile <yaml>`.
- Skills produits par `/setup` (`simulator`, `card-deploy`, `cast-addon`, `new-display`, selon le poste) : les charger
  avant la tâche qu'ils couvrent. Les modifier dans leur gabarit, pas dans `.claude/skills/`.

## Documentation

- Le site de documentation (guide utilisateur et guide développeur, en anglais et en français) est dans un **dépôt
  public à part**, `zilloscope-docs`, placé à côté de celui-ci : `../zilloscope-docs`, ou le chemin de la clé
  `ZS_DOCS` du `.env`. Son mode d'emploi est dans son `README.md`, et sa table des matières dans
  `.vitepress/toc.ts`.
- **La tenir à jour.** Un changement fait ici qui touche ce que la documentation décrit doit mettre à jour, dans
  le même travail, les pages concernées de `zilloscope-docs`, dans les deux langues. Sont concernés :
  - les services, les entités, les options YAML ;
  - le comportement des modes, des effets, des notifications et du flux ;
  - la carte, l'add-on ;
  - les outils et leurs commandes ;
  - les projets d'afficheurs.
- Côté `zilloscope-docs`, `npm test` vérifie que les deux langues avancent ensemble. Une page pas encore écrite se
  met à jour par sa description dans `toc.ts`.
- Si les pixels de Megazillo changent, redessiner aussi les illustrations : `npm run illustrate -- megazillo` dans
  `web/`.
