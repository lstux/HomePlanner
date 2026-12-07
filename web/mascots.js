import { mascotUrl } from "./theme.js";

// Interventions des mascottes, séparées de la logique des routines (ADR-009).
const LINES = {
  welcome: [["fox", "content", "Coucou {name} ! On commence par : {next} ?"], ["rabbit", "content", "Salut {name} ! Première mission : {next}."]],
  early: [["rabbit", "content", "Tu es en avance, bravo ! La suite : {next}."], ["fox", "content", "Super rythme ! On continue avec : {next}."]],
  ontime: [["fox", "content", "Tout va bien. Prochaine étape : {next}."], ["rabbit", "content", "Pile dans les temps ! Maintenant : {next}."]],
  tight: [["rabbit", "think", "Hmm, c'est juste… On se concentre sur : {next}."], ["fox", "think", "Pas le moment de rêvasser ! {next}, c'est parti."]],
  late: [["fox", "comfort", "Pas de panique, une chose à la fois : {next}."], ["rabbit", "comfort", "On a un peu de retard, ça arrive. Allez : {next} !"]],
  passed: [["rabbit", "comfort", "L'heure est passée. On termine tranquillement : {next}."]],
  checked: [["fox", "bravo", "Bravo, {step} : c'est fait !"], ["rabbit", "bravo", "Génial ! {step}, terminé !"], ["fox", "bravo", "Et hop, une de plus !"]],
  unchecked: [["rabbit", "think", "D'accord, on reprend : {step}."]],
  done: [["fox", "bravo", "Mission accomplie, {name} ! Tu peux être fier de toi."], ["rabbit", "bravo", "Tout est prêt, champion·ne !"]],
  empty: [["fox", "think", "Cette routine n'a pas encore d'étapes. Direction les réglages !"]],
};

// Activités calmes proposées quand il reste du temps. Jamais d'écran.
export const SPARE_IDEAS = ["construire en Lego 🧱", "jouer au train en bois 🚂", "faire un dessin 🖍️", "lire quelques pages 📚", "finir un puzzle 🧩"];

// Poses liées aux étapes de routine (étapes par défaut) : image <fox|rabbit>-<pose>.webp dans chaque thème.
// Une pose absente d'un thème est remplacée par l'humeur du moment (voir setMascot) : on peut les ajouter une à une.
export const STEP_POSES = { lever: "wake", dej: "eat", repas: "eat", dents: "teeth", douche: "bath", pyjama: "pyjama" };
// Seules les situations calmes montrent la pose de l'étape ; en retard ou à la fin, l'humeur compte davantage.
const CALM = new Set(["welcome", "early", "ontime"]);

export function pickLine(situation, values, seed, stepId) {
  const list = LINES[situation] || LINES.ontime;
  const [who, mood, text] = list[Math.abs(seed) % list.length];
  const pose = CALM.has(situation) ? STEP_POSES[stepId] : undefined;
  const fallback = mascotUrl(`${who}-${mood}`);
  return { who, mood, pose, fallback, image: pose ? mascotUrl(`${who}-${pose}`) : fallback, text: text.replace(/\{(\w+)\}/g, (_, k) => values[k] ?? "") };
}
