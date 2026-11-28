---
name: card-deploy
description: Déployer la carte Home Assistant des afficheurs zilloscope (custom:zilloscope-card) et les modules miroirs des projets (<projet>.js) sur le HA de l'utilisateur — construction, copie par le partage Samba des seuls fichiers changés, version de la ressource du tableau de bord montée quand la carte elle-même change, contrôle dans le navigateur. À charger avant de copier la carte ou un module sur HA, après un changement du YAML, d'un écran, d'un effet ou de web/card/, ou quand une carte signale « built from another configuration or code ».
---

# Déployer la carte et les modules miroirs

Ce que HA sert sous `/local/zilloscope/` (dossier `/config/www/zilloscope/`, partage Samba
`<ZS_HA_SAMBA>\config`, racine du partage lue dans le `.env`) :

| Fichier | Source | Adresse chargée | Après un changement |
|---|---|---|---|
| `zilloscope-card.js` | `web/card/zilloscope-card.ts` (Vite) | ressource du tableau de bord `/local/zilloscope/zilloscope-card.js?v=<n>` | copier **et monter `<n>`** |
| `<projet>.js` | `build/wasm/<projet>_web.mjs` (miroir, WebAssembly intégré) | par la carte : `<projet>.js?v=<empreinte de l'appareil>` | copier, rien d'autre |

L'empreinte change avec le YAML **et** avec le code qui dessine (`registry.code_digest`) : un module recompilé a
donc une nouvelle adresse, le cache du navigateur ne le masque pas. Jamais `testbed.js` sur HA.

HA de l'utilisateur : `http://<ZS_HA_HOST>:8123`, adresse lue dans le `.env` de la racine du dépôt (clés décrites dans `.env.example`). Tableau de la Zillominee : `/dashboard-zillominee/zillominee`
(appareil) et `/dashboard-zillominee/simulateur` ; de Megazillo : `/lovelace-tests/simulateur`. Tous deux produits par
`projects/<projet>/home-assistant/dashboard.py` (`--json` pour `lovelace/config/save`). Les vues « simulateur » ont le banc de
test dans la carte (option `simulator`, la page du simulateur sur le PC) : il faut le simulateur lancé pour le voir.

## 1. Construire et copier

```bash
cd ~/dev/zilloscope-common
tools/deploy-card.sh --dry-run          # construit, compare au HA (SHA-256), ne copie rien
tools/deploy-card.sh                    # tous les afficheurs (sauf testbed)
tools/deploy-card.sh zillominee         # un seul module (plus la carte)
tools/deploy-card.sh --no-build         # copie ce qui est déjà dans build/card/
```

Le script construit le miroir de chaque projet (`tools/build-wasm.sh <projet> web`, journal
`~/.cache/zilloscope-sim/deploy-card.log`), la carte (`npm run card`), puis copie seulement les fichiers dont le
contenu diffère de celui de HA. Il affiche l'empreinte de chaque module. Une ligne
`zilloscope-card.js changed: raise the version…` impose l'étape 2.

Le module doit avoir la même empreinte que l'appareil qui publie l'état : relancer aussi le simulateur
(`simulator.sh <projet> restart`, skill `simulator`) ; l'appareil réel, lui, ne change qu'avec son firmware.

## 2. Monter la version de la ressource (seulement si la carte a changé)

Pas d'outil MCP pour les ressources : par le Chrome piloté (skill `navigateurs-windows`), dans un onglet HA
(`evaluate_script`) :

```js
async () => {
  const hass = document.querySelector('home-assistant').hass;
  const resources = await hass.callWS({type: 'lovelace/resources'});
  const card = resources.find(r => r.url.startsWith('/local/zilloscope/zilloscope-card.js'));
  const v = Number(new URL(card.url, location.origin).searchParams.get('v') || 0) + 1;
  const url = `/local/zilloscope/zilloscope-card.js?v=${v}`;
  await hass.callWS({type: 'lovelace/resources/update', resource_id: card.id, res_type: card.type, url});
  return url;
}
```

Puis recharger l'onglet. Changer une ressource est visible pour l'utilisateur : le faire seulement dans une tâche
qu'il a demandée (déployer la carte).

## 3. Vérifier

Dans l'onglet du tableau (`evaluate_script`, `waitForStableDom: false`) : les adresses chargées et le message de la
carte.

```js
async () => {
  await new Promise(r => setTimeout(r, 5000));
  const find = (root) => { for (const el of root.querySelectorAll('*')) { if (el.tagName === 'ZILLOSCOPE-CARD') return el;
    if (el.shadowRoot) { const f = find(el.shadowRoot); if (f) return f; } } return null; };
  const message = find(document)?.shadowRoot?.querySelector('.message');
  return { loaded: performance.getEntriesByType('resource').map(e => e.name).filter(n => n.includes('/zilloscope/')),
           message: message && !message.hidden ? message.textContent : null };
}
```

Attendu : `<projet>.js?v=<empreinte affichée par le script>` et aucun message. Puis une capture d'écran pour voir
l'afficheur dessiné. Revenir ensuite à l'onglet du simulateur si une démonstration est en cours.

## Pièges

- **Message « built from another configuration or code »** juste après une copie : l'appareil (ou le simulateur)
  publie encore l'ancienne empreinte, ou le navigateur avait chargé l'ancien module sous la nouvelle adresse avant la
  copie. Relancer le simulateur ; sinon recharger une fois sans cache dans l'onglet :
  `await fetch('/local/zilloscope/<projet>.js?v=<empreinte>', {cache: 'reload'}); location.reload()`.
- **`sim/mirror/mirror.cpp` seul retouché** (la colle du module, absente de l'appareil) : l'empreinte ne change pas,
  même rechargement sans cache.
- **Appareil réel et simulateur du même projet** : un seul module `<projet>.js`. S'ils publient des empreintes
  différentes (firmware plus ancien que le code), la carte de l'un des deux le signale : c'est l'appareil qu'il
  faut mettre à jour, pas le module.
- `powershell.exe` n'est pas dans le PATH de tous les shells : le script l'appelle par son chemin complet. Une erreur
  « Cannot find path » signale que HA ou le partage Samba ne répondent pas.
- Ne jamais toucher aux autres fichiers de `/config/www/`, ni lire `secrets.yaml`.
