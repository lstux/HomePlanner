// Qui est cet appareil, et que peut-il faire ? Logique sans DOM, testée avec Node.
// La centrale fait foi : « me » vient d'elle ({ member, kind: 1 enfant | 2 adulte, ok, admin }).
export const CHILD = 1, ADULT = 2;

export const isAdultMe = (me) => !!me && (me.admin === true || (me.ok === true && me.kind === ADULT));
// Sans centrale (téléphone seul) tout est permis ; avec une centrale, seuls admin et adultes validés.
export const canAct = (paired, me) => !paired || isAdultMe(me);

// Les personnes qu'on peut choisir : adultes d'abord, puis enfants.
export function choices(config) {
  return [
    ...(Array.isArray(config.adults) ? config.adults : []).map((p) => ({ id: p.id, name: p.name, kind: ADULT, color: p.color })),
    ...config.members.map((p) => ({ id: p.id, name: p.name, kind: CHILD, color: p.color })),
  ];
}
export const personOf = (config, id) => choices(config).find((p) => p.id === id) || null;

// « Pas encore choisi » : aucun membre, ou un membre qui n'est plus dans le foyer.
export const needsIdentity = (config, me) => !!me && !personOf(config, me.member);

export function roleText(device) {
  if (device.peer) return "Centrale";
  if (device.admin) return "Admin";
  if (!device.kind) return "Pas encore choisi";
  if (!device.validated) return "En attente de validation";
  return device.kind === ADULT ? "Adulte" : "Enfant";
}
// Une centrale (pas un téléphone) non vue depuis plus de 24 h : signalée dans la liste.
export const STALE_S = 86400;
export const isStale = (device) => !!device.peer && typeof device.seen_s_ago === "number" && device.seen_s_ago > STALE_S;
// Carte, firmware et adresse d'une centrale (ce qu'on sait d'elle), séparés par « · ».
export function centralDetail(info) {
  return [info?.board, info?.firmware && `v${String(info.firmware).replace(/-prototype$/, "")}`, info?.ip].filter(Boolean).join(" · ");
}
// Une ligne lisible pour la liste des appareils.
export function deviceTitle(device, config) {
  if (device.peer) return `🖥️ ${device.name}`;
  const person = personOf(config, device.member);
  return person ? `${person.name} · ${device.name}` : device.name;
}
// Demandes à traiter d'abord, puis le reste dans l'ordre reçu.
export const sortDevices = (list) => [...list].sort((a, b) => Number(!!b.kind && !b.validated) - Number(!!a.kind && !a.validated));
