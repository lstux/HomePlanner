# HomePlanner relay

Service qui permet d'atteindre sa centrale **hors de la maison**, en HTTPS, sans rien ouvrir sur la box : c'est la centrale qui se connecte au relais (écoute longue), et le relais transmet les requêtes des téléphones.

```
téléphone ──HTTPS──▶ nginx ──▶ homeplanner-relay ◀──HTTPS (écoute longue)── centrale
   /h/<foyer>/api/v1/…                 file d'attente par foyer           /relay/v1/poll, /relay/v1/reply/<id>
```

Pour les utilisateurs rien ne change : la WebApp essaie la centrale chez elle, puis le relais. L'API vue par les téléphones est la même (`/api/v1/…`), avec les mêmes jetons d'appareil.

## Ce que le relais laisse passer

Seulement `GET /api/v1/health`, `GET /api/v1/sync/snapshot`, `POST /api/v1/sync/push`, `GET /api/v1/devices` et `POST /api/v1/devices/{identify,validate,admin,revoke}`. **Le jumelage, la mise à jour du firmware et l'admission des satellites ne passent jamais** : ils ne se font qu'à la maison. Corps limité à 16 Ko, requêtes limitées par adresse (120/min par défaut), tentatives de connexion d'une centrale limitées (10 échecs/min).

Le relais voit le contenu des échanges en clair (il termine le TLS) : à héberger chez soi ou chez quelqu'un de confiance. Les jetons d'appareil ne sont pas journalisés.

## Installation

Paquets produits par la CI à chaque version (`relay-vX.Y.Z`) : `.deb`, `.rpm` et `.tar.gz` pour amd64, arm64 et arm7 (Raspberry Pi). Page « Releases » du dépôt.

```sh
sudo dpkg -i homeplanner-relay_X.Y.Z_amd64.deb        # ou : sudo rpm -i homeplanner-relay-X.Y.Z.x86_64.rpm
sudo editor /etc/homeplanner-relay/relay.json          # origines autorisées, authentification
sudo systemctl enable --now homeplanner-relay
```

Avec l'archive `.tar.gz` : copier `homeplanner-relay` dans `/usr/local/bin`, `relay.json` dans `/etc/homeplanner-relay/`, l'unité dans `/etc/systemd/system/` (adapter `ExecStart`), créer l'utilisateur système `homeplanner-relay` et `/var/lib/homeplanner-relay`.

### nginx

Exemple dans `/usr/share/doc/homeplanner-relay/examples/nginx-homeplanner-relay.conf` (domaine à adapter, certificat Let's Encrypt). Points importants : `proxy_buffering off`, `proxy_read_timeout 60s` (l'écoute longue dure 25 s) et `X-Real-IP` (avec `"behind_proxy": true`, c'est cette adresse qui sert aux limites).

### Foyers

Avec `auth.type = "file"` (par défaut), un foyer = un identifiant (2 à 32 caractères : minuscules, chiffres, `-`, `_`) et un secret généré, dont seul un hash est conservé :

```sh
sudo -u homeplanner-relay homeplanner-relay household add dupont      # affiche le secret, une seule fois
sudo -u homeplanner-relay homeplanner-relay household reset dupont    # nouveau secret
sudo -u homeplanner-relay homeplanner-relay household remove dupont
sudo -u homeplanner-relay homeplanner-relay household list
```

On donne à l'administrateur du foyer l'adresse du relais, l'identifiant et le secret : il les saisit sur sa centrale.

Avec `auth.type = "pocketbase"`, les identifiants sont ceux d'une collection d'authentification de PocketBase (`auth.url`, `auth.collection`, par défaut `households`) : identité = identifiant du foyer, mot de passe = secret. Les succès sont gardés 5 minutes en mémoire. Les foyers se gèrent alors dans PocketBase (la commande `household` ne sert pas).

## Protocole centrale ↔ relais

Authentification HTTP Basic (identifiant du foyer, secret) sur les deux routes. HTTPS obligatoire côté nginx ; **la centrale doit vérifier le certificat du relais**.

- `GET /relay/v1/poll` : attend jusqu'à 25 s. `204` si rien à faire, sinon `200` avec
  `{"id":"…","method":"GET|POST","path":"/api/v1/…?…","key":"jeton de l'appareil","body":"corps (texte JSON)"}`.
  La centrale exécute alors la requête sur sa propre API locale (`X-HomePlanner-Key: <key>`), puis immédiatement :
- `POST /relay/v1/reply/<id>` avec `{"status":200,"content_type":"application/json","body":"réponse"}` (256 Ko au plus). `204` si prise en compte, `404` si le téléphone a abandonné entre-temps.
- Puis elle relance un `poll`. Une centrale qui n'a pas appelé `poll` depuis ~60 s est considérée hors ligne : le téléphone reçoit `503 {"error":"centrale_hors_ligne"}`. Sans réponse en 20 s : `504 {"error":"centrale_trop_lente"}`.

## Développement

```sh
cd server
go test -race ./...
VERSION=0.1.0 ./build-packages.sh     # binaires et .tar.gz ; .deb/.rpm si nfpm est installé
```

Aucune dépendance en dehors de la bibliothèque standard de Go.
