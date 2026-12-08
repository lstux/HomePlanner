// Météo : calculs sans écran (testés à part). Les données viennent d'Open-Meteo (heure et jour du lieu choisi).

const DIRECTIONS = ["N", "NE", "E", "SE", "S", "SO", "O", "NO"];
export const windDirection = (deg) => (Number.isFinite(deg) ? DIRECTIONS[Math.round((((deg % 360) + 360) % 360) / 45) % 8] : "");

// Échelle de l'indice UV de l'OMS.
export function uvLabel(uv) {
  if (!Number.isFinite(uv)) return "";
  if (uv < 3) return "Faible";
  if (uv < 6) return "Modéré";
  if (uv < 8) return "Fort";
  if (uv < 11) return "Très fort";
  return "Extrême";
}

export function windLabel(kmh) {
  if (!Number.isFinite(kmh)) return "";
  if (kmh < 6) return "Calme";
  if (kmh < 20) return "Brise légère";
  if (kmh < 39) return "Vent modéré";
  if (kmh < 62) return "Vent fort";
  return "Tempête";
}

const NUMBER = new Intl.NumberFormat("fr-FR", { maximumFractionDigits: 1 });
export const formatNumber = (value) => NUMBER.format(value);
export const rainAmount = (mm) => (!Number.isFinite(mm) ? "" : mm < 0.1 ? "Aucune" : `${formatNumber(mm)} mm`);

// « 2026-12-08T08:12 » → « 08 h 12 »
export function clockLabel(iso) {
  const m = /T(\d\d):(\d\d)/.exec(String(iso || ""));
  return m ? `${m[1]} h ${m[2]}` : "";
}
export const hourLabel = (iso) => {
  const m = /T(\d\d)/.exec(String(iso || ""));
  return m ? `${Number(m[1])} h` : "";
};

// Le soleil est couché : la lune remplace le grand soleil, un nuage les éclaircies.
export function hourIcon(code, isDay, describeIcon) {
  if (isDay === 0 && code === 0) return "🌙";
  if (isDay === 0 && code <= 2) return "☁️";
  return describeIcon;
}

const hourAt = (h, i) => ({
  time: h.time[i], code: h.weather_code?.[i] ?? 0, temp: h.temperature_2m?.[i], rain: h.precipitation_probability?.[i] ?? 0,
  mm: h.precipitation?.[i] ?? 0, wind: h.wind_speed_10m?.[i], isDay: h.is_day?.[i] ?? 1,
});

// Les prochaines heures, à partir de l'heure courante du lieu (et non de celle de l'appareil).
export function hoursFrom(data, nowMs, count = 24) {
  const h = data?.hourly;
  if (!h?.time?.length) return [];
  const here = new Date(nowMs + (data.utc_offset_seconds || 0) * 1000).toISOString().slice(0, 13);
  const start = h.time.findIndex((t) => t.slice(0, 13) >= here);
  if (start < 0) return [];
  const out = [];
  for (let i = start; i < h.time.length && out.length < count; i++) {
    out.push(hourAt(h, i));
  }
  return out;
}

// Les heures de pluie d'une liste d'heures : « de 14 h à 17 h » (plusieurs plages possibles), « » s'il ne pleut pas.
export function rainSpans(hours) {
  const wet = (h) => h.rain >= 50 || h.mm >= 0.2;
  const spans = [];
  for (let i = 0; i < hours.length; i++) {
    if (!wet(hours[i])) continue;
    let j = i;
    while (j + 1 < hours.length && wet(hours[j + 1])) j++;
    const first = Number(/T(\d\d)/.exec(hours[i].time)[1]), last = Number(/T(\d\d)/.exec(hours[j].time)[1]) + 1;
    spans.push(i === j ? `vers ${first} h` : `de ${first} h à ${last % 24} h`);
    i = j;
  }
  return spans.slice(0, 3).join(", ");
}

// Les heures d'un jour donné (« 2026-12-08 »).
export function hoursOfDay(data, date) {
  const h = data?.hourly;
  if (!h?.time) return [];
  const out = [];
  h.time.forEach((time, i) => {
    if (time.startsWith(date)) out.push(hourAt(h, i));
  });
  return out;
}

// Les jours de la prévision, avec tout ce que fournit Open-Meteo (les champs absents d'une ancienne prévision restent indéfinis).
export function daysOf(data) {
  const d = data?.daily;
  if (!d?.time) return [];
  return d.time.map((date, i) => ({
    date, code: d.weather_code[i], max: d.temperature_2m_max[i], min: d.temperature_2m_min[i], rain: d.precipitation_probability_max?.[i] ?? 0,
    mm: d.precipitation_sum?.[i], snow: d.snowfall_sum?.[i], wind: d.wind_speed_10m_max?.[i], gust: d.wind_gusts_10m_max?.[i],
    uv: d.uv_index_max?.[i], sunrise: d.sunrise?.[i], sunset: d.sunset?.[i],
  }));
}

// Position (en %) de la plage min-max d'un jour dans celle de la semaine, pour la barre de température.
export function rangeBar(day, weekMin, weekMax) {
  const span = Math.max(1, weekMax - weekMin);
  const left = Math.round(((day.min - weekMin) / span) * 100);
  const width = Math.max(6, Math.round(((day.max - day.min) / span) * 100));
  return { left: Math.min(left, 100 - width), width };
}

// Une phrase en plus du conseil quand le vent ou le soleil le demandent.
export function extraAdvice({ wind, gust, uv, max }) {
  if (gust >= 60) return "Rafales fortes : attention dehors.";
  if (wind >= 35) return "Ça souffle : un coupe-vent sera utile.";
  if (uv >= 6 && max >= 15) return "Soleil fort : crème et lunettes.";
  return "";
}
