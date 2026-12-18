// Accès à la centrale hors de la maison, par le relais (dossier server/ du dépôt).
// La centrale donne son adresse de relais et l'identifiant du foyer quand on est chez soi ; l'application les garde
// et s'en sert quand la centrale n'est pas joignable. Le secret du foyer ne quitte jamais la centrale.

// Ce que le relais accepte de transmettre (même liste que le service) : jamais le jumelage, les mises à jour ni ce réglage.
const ROUTES = [
  ["GET", /^\/api\/v1\/health$/], ["GET", /^\/api\/v1\/sync\/snapshot$/], ["POST", /^\/api\/v1\/sync\/push$/], ["GET", /^\/api\/v1\/devices$/],
  ["POST", /^\/api\/v1\/devices\/(identify|validate|admin|revoke)$/],
  ["GET", /^\/api\/v1\/messages$/], ["POST", /^\/api\/v1\/messages(\/delete|\/read)?$/],
];

export const householdOk = (id) => /^[a-z0-9][a-z0-9_-]{1,31}$/.test(String(id || ""));

// Adresse du relais : https obligatoire, sans « / » final ; "" si elle est refusée.
export function relayAddress(value) {
  const text = String(value || "").trim().replace(/\/+$/, "");
  try {
    const url = new URL(text);
    if (url.protocol !== "https:" || url.search || url.hash || !url.hostname) return "";
    return text;
  } catch { return ""; }
}

// { url, household } valide, sinon null.
export function parseRemote(value) {
  const data = typeof value === "string" ? (() => { try { return JSON.parse(value); } catch { return null; } })() : value;
  const url = relayAddress(data?.url);
  return url && householdOk(data?.household) ? { url, household: data.household } : null;
}

export function relayable(method, path) {
  const [route, query = ""] = String(path).split("?");
  if (query && (method !== "GET" || !/^[A-Za-z0-9_:,=&.-]{0,256}$/.test(query))) return false;
  return ROUTES.some(([m, re]) => m === method && re.test(route));
}

// Adresse de la requête à travers le relais, ou null si elle n'est pas relayée.
export function relayUrl(remote, method, path) {
  return remote && relayable(method, path) ? `${remote.url}/h/${remote.household}${path}` : null;
}

// Réponse de /api/v1/remote → ce qu'on garde (null : rien à garder, vide : la centrale n'a plus d'accès).
export function remoteToKeep(info) {
  if (!info || info.supported === false) return null;
  return info.configured ? parseRemote(info) : "";
}

export function remoteStateText(info) {
  if (!info) return "Firmware de la centrale à mettre à jour pour utiliser le relais.";
  if (!info.supported) return "Cette centrale ne gère pas le relais (carte sans écran tactile).";
  if (!info.configured) return "Pas de relais configuré : la maison n'est joignable que sur son réseau.";
  if (info.connected) return `Relais joint il y a ${info.last_ok_seconds ?? 0} s · ${info.served ?? 0} requête(s) traitée(s).`;
  if (!info.error) return "Connexion au relais en cours…";
  return `Relais injoignable${info.error ? ` (${info.error})` : ""}. Vérifie l'adresse, l'identifiant et le secret.`;
}

// Message quand le relais répond mais que la centrale ne suit pas.
export function relayStatusMessage(status) {
  if (status === 503) return "La centrale est hors ligne (le relais ne la voit plus).";
  if (status === 504) return "La centrale ne répond pas à temps (par le relais).";
  if (status === 429) return "Trop de requêtes vers le relais, réessaie dans une minute.";
  return "";
}
