---
name: cast-addon
description: Recompiler le relais E1.31 et le service de diffusion DLNA du socle zilloscope (addon/relay, addon/cast) et redéployer l'add-on Home Assistant « Zilloscope Cast » (plusieurs afficheurs) sur le HA de l'utilisateur — binaires Rust musl compilés sur le PC, copie dans le partage Samba addons, version montée puis mise à jour installée par le MCP Home Assistant, ajout d'un afficheur à ses options, contrôles. À charger avant de mettre à jour, reconstruire, réinstaller, régler ou dépanner l'add-on, ou après une modification de addon/ à essayer sur HA.
---

# Redéployer l'add-on Zilloscope Cast

L'add-on (`addon/zilloscope_cast/`, slug `local_zilloscope_cast`) fait tourner deux binaires dans un conteneur :
le relais `zilloscope-relay` et le service `zilloscope-cast`, pour **tous les afficheurs** de sa liste `displays`.
Les binaires sont **compilés sur le PC**, jamais sur HA ; le Supervisor ne fait qu'empiler l'image Alpine, son
ffmpeg et les binaires. Options et réseau : `addon/zilloscope_cast/DOCS.md` ; dossiers : `addon/README.md`.

HA de l'utilisateur : `http://<ZS_HA_HOST>:8123` (adresse lue dans le `.env` de la racine du dépôt, clés décrites dans `.env.example`), HA OS (VM amd64). Partage :
`<ZS_HA_SAMBA>\addons\zilloscope_cast` (racine du partage lue dans le `.env`). Entité de mise à jour : celle de l'add-on, `update.zilloscope_cast_…`
(son nom suit la langue de HA), notée `<update>` ci-dessous ; la trouver par `homeassistant__render_template` :
`{{ states.update | selectattr('entity_id', 'search', 'zilloscope_cast') | map(attribute='entity_id') | list }}`.

Afficheurs servis (2026-11-27) : Zillominee (univers 101 à 106, `zillominee.local`), Zillominee Sim (111 à 116, le
PC port 5568), Megazillo (1 à 73, `megazillo.local`), Megazillo Sim (201 à 273, le PC port 5588). Ports standard :
E1.31 5568, cartes 8771, lecteurs DLNA 8772 à 8775 dans cet ordre. L'ancien add-on « Megazillo Cast » est désinstallé ;
son dossier `megazillo_cast` reste dans le partage.

## 1. Compiler en montant la version

```bash
cd ~/dev/zilloscope-common
addon/build.sh --bump           # tests + clippy -D warnings, version +1 (0.1.0 -> 0.1.1), musl statique dans zilloscope_cast/bin/
addon/build.sh --quick --bump   # sans tests ni clippy (essais répétés)
```

**Toujours `--bump` pour un déploiement** : HA ne réinstalle qu'un add-on dont la version change, et ne relit
`config.yaml` (options par défaut, schéma, ports) qu'à ce moment-là. Pour une option nouvelle, monter le mineur à la
main dans `config.yaml` (`0.1.4` -> `0.2.0`). Cible `x86_64-unknown-linux-musl` (installée).

## 2. Copier dans le partage

```bash
addon/install.sh                # vérifie que tout est là, copie zilloscope_cast/ seul par PowerShell, liste
```

Ne jamais toucher aux autres dossiers du partage (l'ancien `megazillo_cast`, et ceux de l'utilisateur). « Cannot find path » :
HA ou le partage Samba ne répondent pas.

## 3. Installer la mise à jour par le MCP Home Assistant

1. `homeassistant.update_entity`, cible `<update>` (le Supervisor relit les add-ons).
   Relire jusqu'à la nouvelle version, 30 s au plus, avec `homeassistant__render_template` :
   `{{ state_attr('<update>','installed_version') }} -> {{ state_attr('<update>','latest_version') }}`
2. `update.install`, même cible, `data: {"backup": false}`. L'image se refait en quelques secondes, l'add-on
   redémarre.

Ne pas compter sur la mise à jour automatique du Supervisor (toutes les 16 h, un jour d'attente, une sauvegarde à
chaque fois).

## 4. Vérifier

- **Supervisor** : `hassio__get_logs`, source `supervisor`, `contains: "zilloscope"`. Attendu : `Build … done`,
  `App 'local_zilloscope_cast' successfully updated`, `Starting Docker app … with version …`. Chercher aussi
  `contains: "zilloscope_cast/"` : un YAML illisible (traductions comprises) n'y est qu'un avertissement.
- **Relais** (sans jeton) : `/status` liste chaque afficheur, sa plage d'univers et ses sources.
  ```bash
  . tools/local_env.sh; HA=$(zs_env ZS_HA_HOST)   # depuis la racine du dépôt
  curl -s --max-time 3 http://$HA:8771/status | head -c 400
  curl -s --max-time 3 http://$HA:8772/description.xml | grep -o '<friendlyName>[^<]*</friendlyName>\|<UDN>[^<]*</UDN>'
  ```
  Un lecteur DLNA par afficheur : 8772 pour le premier de la liste, 8773 pour le suivant… L'UDN de chacun reste
  le même d'une version à l'autre : rien à refaire dans HA.
- **Journal de l'add-on** : source `app:local_zilloscope_cast` de `hassio__get_logs` si le MCP la propose (liste
  figée au branchement du MCP) ; sinon par Chrome (section 6). Une plage d'univers qui chevauche une autre ou deux
  afficheurs du même nom : l'add-on refuse de démarrer et le dit là.
- **Lecteur** : `media_player.<afficheur>` (ex. `media_player.zillominee`) à `idle`. Essai : `media_player.play_media`
  dessus ; l'afficheur ciblé passe en mode `stream`, `/status` montre la source de diffusion à sa priorité (150).
- **Carte** : `relay: ws://<ZS_HA_HOST>:8771/ws/<nom en minuscules>` ; elle montre les images relayées pendant
  un flux.

## 5. Ajouter ou régler un afficheur

Les options vivent dans HA, pas dans `config.yaml` (qui ne donne que les valeurs du premier démarrage). Lire puis
réécrire **toutes** les options d'un coup, par Chrome (section 6), puis redémarrer l'add-on :

```js
const info = await api(`/addons/${slug}/info`);
const displays = [...info.options.displays,
  {name: 'Megazillo', target: 'megazillo.local:5568', width: 192, height: 64, universe: 1}];
await api(`/addons/${slug}/options`, 'post', {options: {...info.options, displays}});
await api(`/addons/${slug}/restart`, 'post');
```

Plage d'univers en entrée : `ceil(largeur × hauteur / 170)` univers à partir de `universe`, sans chevauchement
(Zillominee : 101 à 106). Un nouvel afficheur sans lecteur DLNA dans HA : l'ajouter par l'intégration DLNA (il est proposé
d'office dans la liste) ; pour qu'il reprenne un nom d'entité déjà pris, supprimer d'abord l'ancienne entrée DLNA.
Une cible `.local` qui ne se résout pas retarde le démarrage du relais de quelques secondes (sans gravité). `device_universe` = le `e131_universe` du YAML de l'appareil. `target` vide : le relais
ne renvoie rien (afficheur pas encore en service). Changer les options est visible dans HA : seulement à la demande
de l'utilisateur.

## 6. Par Chrome, seulement si besoin

Journal, options, reconstruction sans changer de version. Skill `navigateurs-windows`, ouvrir
`http://<ZS_HA_HOST>:8123/config/app/local_zilloscope_cast/info`, puis dans cet onglet (`evaluate_script`) :

```js
async () => {
  const hass = document.querySelector('home-assistant').hass;
  const api = (endpoint, method = 'get', data, timeout) =>
    hass.callWS({type: 'supervisor/api', endpoint, method, ...(data ? {data} : {}), ...(timeout ? {timeout} : {})});
  const slug = 'local_zilloscope_cast';
  // await api(`/addons/${slug}/rebuild`, 'post', null, 600);                  // same version
  const logs = await fetch(`/api/hassio/addons/${slug}/logs`, {
    headers: {Authorization: `Bearer ${hass.auth.data.access_token}`},
  }).then(r => r.text());
  return logs.trim().split('\n').slice(-15);
}
```

Revenir ensuite à l'onglet du simulateur si une démonstration est en cours.

## Pièges

- **Pas de renderer DLNA lancé sur le PC en même temps** (`addon/target/.../zilloscope-cast`) : deux lecteurs du
  même nom sur le réseau. `pgrep -x zilloscope-cast` ; arrêter par `pkill -x` (jamais `pkill -f`).
- **Pas de redémarrage de HA** sans l'accord de l'utilisateur ; une mise à jour de l'add-on n'en a pas besoin.
- **YAML des traductions** : valeurs entre guillemets ; un « : » à la française casse le fichier.
- **Music Assistant** crée aussi son lecteur (`media_player.<nom>_2`) pour chaque renderer : doublon connu, laissé
  à l'utilisateur.
- **Redémarrer sans rien changer** : `hassio.app_restart` par le MCP, `data: {"app": "local_zilloscope_cast"}`.
- **Ne jamais lire `secrets.yaml`.** Le jeton de la page HA ne sert que dans l'onglet, jamais dans un shell ni un
  fichier.
