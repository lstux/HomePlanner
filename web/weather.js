// Météo : prévisions Open-Meteo (sans clé), gardées en cache pour le hors ligne.
import { $, el } from "./dom.js";
import { mascotUrl } from "./theme.js";
import { clockLabel, daysOf, extraAdvice, formatNumber, hourIcon, hourLabel, hoursFrom, hoursOfDay, rainAmount, rainSpans, rangeBar,
  uvLabel, windDirection, windLabel } from "./weather-detail.js";

const CACHE = "home.weather.v2";
const FRESH_MS = 30 * 60 * 1000;

export function describe(code) {
  if (code === 0) return ["☀️", "Grand soleil"];
  if (code <= 2) return ["🌤️", "Quelques nuages"];
  if (code === 3) return ["☁️", "Nuageux"];
  if (code === 45 || code === 48) return ["🌫️", "Brouillard"];
  if (code >= 51 && code <= 57) return ["🌦️", "Bruine"];
  if ((code >= 71 && code <= 77) || code === 85 || code === 86) return ["❄️", "Neige"];
  if ((code >= 61 && code <= 67) || (code >= 80 && code <= 82)) return ["🌧️", "Pluie"];
  if (code >= 95) return ["⛈️", "Orage"];
  return ["🌡️", "Temps variable"];
}

// Conseil d'habillage pour la journée ; le vent fort ou le soleil fort ajoutent une phrase (sauf orage et neige, déjà explicites).
export function advice(day) {
  const tip = baseAdvice(day);
  const extra = day.code >= 95 || describe(day.code)[0] === "❄️" ? "" : extraAdvice(day);
  return extra ? { ...tip, text: `${tip.text} ${extra}` } : tip;
}

function baseAdvice({ code, min, max, rain }) {
  const icon = describe(code)[0];
  if (code >= 95) return { who: "rabbit", mood: "think", text: "Orage possible : on reste à l'abri s'il gronde." };
  if (icon === "❄️") return { who: "fox", mood: "bravo", text: "De la neige ! Bonnet, gants et bottes." };
  if (rain >= 50 || icon === "🌧️") return { who: "fox", mood: "think", text: "Risque de pluie : prends ton manteau de pluie." };
  if (max < 8) return { who: "rabbit", mood: "think", text: "Il fait froid : gros manteau et bonnet." };
  if (min < 12) return { who: "rabbit", mood: "content", text: "Un peu frais : une veste sera parfaite." };
  if (max >= 27) return { who: "fox", mood: "content", text: "Il fait chaud : casquette, et pense à boire !" };
  return { who: "rabbit", mood: "content", text: "Temps agréable, bonne journée !" };
}

export async function searchTown(name) {
  const url = `https://geocoding-api.open-meteo.com/v1/search?count=5&language=fr&name=${encodeURIComponent(name)}`;
  const response = await fetch(url, { signal: AbortSignal.timeout(10000) });
  if (!response.ok) throw new Error("Recherche indisponible");
  return (await response.json()).results || [];
}

function read() { try { return JSON.parse(localStorage.getItem(CACHE)); } catch { return null; } }

export function initWeather(app) {
  let loading = false, lastTry = 0, error = "";
  const place = () => app.config.weather;
  const cached = () => { const c = read(), p = place(); return c && p && c.lat === p.lat && c.lon === p.lon ? c : null; };

  async function refresh(force) {
    const p = place(), c = cached();
    if (!p || loading || (!force && c && Date.now() - c.fetched < FRESH_MS) || (!force && Date.now() - lastTry < 60000)) return;
    loading = true; lastTry = Date.now();
    try {
      const url = `https://api.open-meteo.com/v1/forecast?latitude=${p.lat}&longitude=${p.lon}`
        + "&current=temperature_2m,apparent_temperature,weather_code,relative_humidity_2m,pressure_msl,wind_speed_10m,wind_gusts_10m,wind_direction_10m"
        + "&hourly=temperature_2m,weather_code,precipitation_probability,precipitation,wind_speed_10m,is_day"
        + "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,precipitation_sum,snowfall_sum,wind_speed_10m_max,wind_gusts_10m_max,uv_index_max,sunrise,sunset"
        + "&timezone=auto&forecast_days=7";
      const response = await fetch(url, { signal: AbortSignal.timeout(10000) });
      if (!response.ok) throw new Error();
      const data = await response.json();
      localStorage.setItem(CACHE, JSON.stringify({ lat: p.lat, lon: p.lon, fetched: Date.now(), data }));
      error = "";
    } catch { error = "Météo indisponible pour le moment."; }
    loading = false;
    render();
    app.weatherChanged?.();
  }

  // Journées à partir d'aujourd'hui dans la prévision en cache (aucune si elle est trop ancienne).
  function days() {
    const today = new Date().toLocaleDateString("sv-SE");
    return daysOf(cached()?.data).filter((day) => day.date >= today);
  }

  let openDate = null;  // jour déplié dans la liste des jours

  const fact = (icon, label, value, note) => el("li", { className: "fact" }, el("span", { className: "fact-icon", textContent: icon }),
    el("small", { textContent: label }), el("strong", { textContent: value }), note ? el("small", { className: "fact-note", textContent: note }) : null);

  // Les chiffres du moment, ou à défaut ceux de la journée si la prévision est ancienne.
  function nowFacts(day, now, recent) {
    const facts = [];
    if (recent) {
      const dir = windDirection(now.wind_direction_10m);
      facts.push(fact("💨", "Vent", `${Math.round(now.wind_speed_10m)} km/h${dir ? " " + dir : ""}`, windLabel(now.wind_speed_10m)));
      facts.push(fact("🌬️", "Rafales", `${Math.round(now.wind_gusts_10m)} km/h`));
      facts.push(fact("💧", "Humidité", `${Math.round(now.relative_humidity_2m)} %`));
      facts.push(fact("🧭", "Pression", `${Math.round(now.pressure_msl)} hPa`));
    } else if (Number.isFinite(day.wind)) facts.push(fact("💨", "Vent max", `${Math.round(day.wind)} km/h`, windLabel(day.wind)));
    if (Number.isFinite(day.uv)) facts.push(fact("🌞", "UV du jour", String(Math.round(day.uv)), uvLabel(day.uv)));
    if (Number.isFinite(day.mm)) facts.push(fact("🌧️", "Pluie du jour", rainAmount(day.mm), day.snow > 0 ? `❄️ ${formatNumber(day.snow)} cm de neige` : ""));
    if (day.sunrise) facts.push(fact("🌅", "Lever", clockLabel(day.sunrise)));
    if (day.sunset) facts.push(fact("🌇", "Coucher", clockLabel(day.sunset)));
    return facts;
  }

  // Les 24 prochaines heures : une courbe de température au-dessus d'une carte par heure (pluie en barre).
  function hoursView(hours) {
    const STEP = 64, HEIGHT = 54, PAD = 10;
    const temps = hours.map((h) => h.temp), low = Math.min(...temps), high = Math.max(...temps), span = Math.max(1, high - low);
    const points = hours.map((h, i) => [i * STEP + STEP / 2, PAD + ((high - h.temp) / span) * (HEIGHT - 2 * PAD)]);
    const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
    svg.setAttribute("viewBox", `0 0 ${hours.length * STEP} ${HEIGHT}`);
    svg.setAttribute("width", hours.length * STEP);
    svg.setAttribute("height", HEIGHT);
    svg.setAttribute("aria-hidden", "true");
    svg.classList.add("hours-curve");
    const line = document.createElementNS("http://www.w3.org/2000/svg", "polyline");
    line.setAttribute("points", points.map((p) => p.join(",")).join(" "));
    svg.append(line, ...points.map(([x, y]) => { const c = document.createElementNS("http://www.w3.org/2000/svg", "circle"); c.setAttribute("cx", x); c.setAttribute("cy", y); c.setAttribute("r", 3.5); return c; }));
    const cards = hours.map((h, i) => {
      const [icon, text] = describe(h.code);
      const bar = el("i", { className: "rain-bar" }, el("b", { style: `height:${Math.min(100, h.rain)}%` }));
      return el("li", { className: "hour" }, el("small", { textContent: i === 0 ? "Maintenant" : hourLabel(h.time) }),
        el("span", { className: "day-icon", textContent: hourIcon(h.code, h.isDay, icon), title: text }),
        el("strong", { textContent: `${Math.round(h.temp)}°` }), bar, el("small", { textContent: `${h.rain} %` }));
    });
    return el("div", { className: "hours-inner" }, svg, el("ul", {}, ...cards));
  }

  // Une journée de la semaine : la ligne, et dessous le détail quand elle est dépliée.
  function dayRow(day, i, all, data) {
    const weekMin = Math.min(...all.map((d) => d.min)), weekMax = Math.max(...all.map((d) => d.max));
    const bar = rangeBar(day, weekMin, weekMax), [icon, text] = describe(day.code);
    const name = i === 0 ? "Aujourd'hui" : i === 1 ? "Demain" : new Date(day.date + "T12:00").toLocaleDateString("fr-FR", { weekday: "long" });
    const open = openDate === day.date;
    const head = el("button", { type: "button", className: "day-row", ariaExpanded: String(open), ariaLabel: `${name} : ${text}, ${Math.round(day.min)} à ${Math.round(day.max)} degrés` },
      el("span", { className: "day-name", textContent: name }), el("span", { className: "day-icon", textContent: icon, title: text }),
      el("span", { className: "day-rain", textContent: `💧 ${day.rain} %` }),
      el("span", { className: "day-temps" }, el("span", { textContent: `${Math.round(day.min)}°` }),
        el("i", { className: "range" }, el("b", { style: `left:${bar.left}%;width:${bar.width}%` })), el("strong", { textContent: `${Math.round(day.max)}°` })),
      el("span", { className: "chevron", textContent: "›", ariaHidden: "true" }));
    head.onclick = () => { openDate = open ? null : day.date; render(); };
    const li = el("li", { className: "day" + (open ? " open" : "") }, head);
    if (open) {
      const spans = rainSpans(hoursOfDay(data, day.date));
      const details = [];
      if (Number.isFinite(day.mm)) details.push(fact("🌧️", "Pluie", rainAmount(day.mm), day.snow > 0 ? `❄️ ${formatNumber(day.snow)} cm de neige` : spans));
      if (Number.isFinite(day.wind)) details.push(fact("💨", "Vent max", `${Math.round(day.wind)} km/h`, Number.isFinite(day.gust) ? `rafales ${Math.round(day.gust)} km/h` : windLabel(day.wind)));
      if (Number.isFinite(day.uv)) details.push(fact("🌞", "UV max", String(Math.round(day.uv)), uvLabel(day.uv)));
      if (day.sunrise) details.push(fact("🌅", "Soleil", clockLabel(day.sunrise), "jusqu'à " + clockLabel(day.sunset)));
      li.append(el("div", { className: "day-detail" }, el("p", { className: "day-summary", textContent: `${icon} ${text}` }),
        el("ul", { className: "facts compact" }, ...details)));
    }
    return li;
  }

  function render() {
    const p = place(), c = cached(), list = days();
    const chip = $("weather-chip");
    chip.hidden = !list.length;
    if (list.length) chip.textContent = `${describe(list[0].code)[0]} ${Math.round(list[0].min)}° / ${Math.round(list[0].max)}° · ${advice(list[0]).text}`;
    $("weather-place").textContent = p ? p.name : "Choisis une ville";
    $("weather-error").textContent = error;
    $("weather-body").hidden = !list.length;
    if (!list.length) return;
    const tip = advice(list[0]);
    $("weather-mascot").src = mascotUrl(`${tip.who}-${tip.mood}`);
    $("weather-advice").textContent = tip.text;
    const now = c.data.current;
    const recent = Date.now() - c.fetched < 3 * 3600 * 1000;
    $("weather-now").textContent = recent ? `${describe(now.weather_code)[0]} ${Math.round(now.temperature_2m)}°` : describe(list[0].code)[0];
    $("weather-feel").textContent = recent ? `${describe(now.weather_code)[1]} · ressenti ${Math.round(now.apparent_temperature)}°`
      : "Prévision enregistrée le " + new Date(c.fetched).toLocaleString("fr-FR");
    $("weather-facts").replaceChildren(...nowFacts(list[0], now, recent));

    const hours = recent ? hoursFrom(c.data, Date.now(), 24) : [];
    $("weather-hours-panel").hidden = !hours.length;
    if (hours.length) {
      $("weather-hours").replaceChildren(hoursView(hours));
      const spans = rainSpans(hours);
      $("weather-rain").textContent = spans ? `🌧️ Pluie attendue ${spans}.` : "☀️ Pas de pluie prévue dans les 24 prochaines heures.";
    }
    if (!openDate || !list.some((d) => d.date === openDate)) openDate = list[0].date;
    $("weather-days").replaceChildren(...list.map((day, i) => dayRow(day, i, list, c.data)));
  }

  function choose(name, lat, lon) {
    if (!app.adult()) return;
    // Position arrondie : une précision d'environ 1 km suffit à la météo.
    app.config.weather = { name, lat: Math.round(lat * 100) / 100, lon: Math.round(lon * 100) / 100 };
    app.configChanged();
    $("town-results").replaceChildren();
    $("town-input").value = "";
    refresh(true); render();
  }

  $("town-form").onsubmit = async (event) => {
    event.preventDefault();
    const name = $("town-input").value.trim();
    if (!name) return;
    try {
      const results = await searchTown(name);
      error = results.length ? "" : "Aucune ville trouvée.";
      $("town-results").replaceChildren(...results.map((r) => el("li", {}, el("button", { type: "button", className: "button secondary",
        textContent: [r.name, r.admin1, r.country].filter(Boolean).join(", "), onclick: () => choose(r.name, r.latitude, r.longitude) }))));
    } catch (e) { error = e.message; }
    render();
  };
  $("locate").onclick = () => navigator.geolocation?.getCurrentPosition(
    (pos) => choose("Ma position", pos.coords.latitude, pos.coords.longitude),
    () => { error = "Position indisponible."; render(); }, { timeout: 10000 });

  return { render, refresh, days };
}
