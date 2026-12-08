import test from "node:test";
import assert from "node:assert/strict";
import { windDirection, uvLabel, windLabel, rainAmount, clockLabel, hourLabel, hourIcon, hoursFrom, hoursOfDay, rainSpans, daysOf, rangeBar, extraAdvice } from "../weather-detail.js";
import { advice } from "../weather.js";

const hourly = (rows) => ({
  time: rows.map((r) => r[0]), temperature_2m: rows.map((r) => r[1]), weather_code: rows.map((r) => r[2]), precipitation_probability: rows.map((r) => r[3]),
  precipitation: rows.map((r) => r[4]), wind_speed_10m: rows.map(() => 10), is_day: rows.map((r) => r[5] ?? 1),
});

test("vent, UV et pluie : libellés", () => {
  assert.deepEqual([0, 45, 90, 180, 270, 315, 359, 360].map(windDirection), ["N", "NE", "E", "S", "O", "NO", "N", "N"]);
  assert.equal(windDirection(undefined), "");
  assert.deepEqual([1, 3, 6, 8, 11, 14].map(uvLabel), ["Faible", "Modéré", "Fort", "Très fort", "Extrême", "Extrême"]);
  assert.deepEqual([2, 12, 30, 50, 80].map(windLabel), ["Calme", "Brise légère", "Vent modéré", "Vent fort", "Tempête"]);
  assert.equal(rainAmount(0), "Aucune");
  assert.equal(rainAmount(2.44), "2,4 mm");
  assert.equal(clockLabel("2026-12-08T08:12"), "08 h 12");
  assert.equal(hourLabel("2026-12-08T07:00"), "7 h");
  assert.equal(hourIcon(0, 0, "☀️"), "🌙");
  assert.equal(hourIcon(2, 0, "🌤️"), "☁️");
  assert.equal(hourIcon(61, 0, "🌧️"), "🌧️");
  assert.equal(hourIcon(0, 1, "☀️"), "☀️");
});

test("les prochaines heures partent de l'heure du lieu, pas de celle de l'appareil", () => {
  const rows = [];
  for (let h = 0; h < 48; h++) rows.push([`2026-12-${h < 24 ? "08" : "09"}T${String(h % 24).padStart(2, "0")}:00`, 5 + (h % 24), 1, 0, 0]);
  const data = { utc_offset_seconds: 3600, hourly: hourly(rows) };
  // 17 h 40 UTC = 18 h 40 à Paris : la première heure retenue est 18 h.
  const hours = hoursFrom(data, Date.UTC(2026, 11, 8, 17, 40), 24);
  assert.equal(hours.length, 24);
  assert.equal(hours[0].time, "2026-12-08T18:00");
  assert.equal(hours[23].time, "2026-12-09T17:00");
  assert.equal(hoursFrom(data, Date.UTC(2026, 11, 20), 24).length, 0);  // prévision trop ancienne
  assert.deepEqual(hoursFrom({}, 0), []);
  assert.equal(hoursOfDay(data, "2026-12-09").length, 24);
  assert.equal(hoursOfDay(data, "2027-01-01").length, 0);
});

test("plages de pluie", () => {
  const rows = [["2026-12-08T10:00", 8, 3, 10, 0], ["2026-12-08T11:00", 8, 61, 70, 0.4], ["2026-12-08T12:00", 8, 61, 90, 1], ["2026-12-08T13:00", 8, 3, 20, 0],
    ["2026-12-08T14:00", 8, 3, 20, 0], ["2026-12-08T15:00", 8, 61, 40, 0.3], ["2026-12-08T16:00", 8, 3, 0, 0]];
  const hours = hoursOfDay({ hourly: hourly(rows) }, "2026-12-08");
  assert.equal(rainSpans(hours), "de 11 h à 13 h, vers 15 h");
  assert.equal(rainSpans(hours.slice(3, 5)), "");
  assert.equal(rainSpans([]), "");
});

test("jours : champs d'Open-Meteo, anciens champs absents tolérés", () => {
  const days = daysOf({ daily: { time: ["2026-12-08", "2026-12-09"], weather_code: [61, 0], temperature_2m_max: [10, 12], temperature_2m_min: [4, 2],
    precipitation_probability_max: [80, 5], precipitation_sum: [3.2, 0], snowfall_sum: [0, 0], wind_speed_10m_max: [30, 12], wind_gusts_10m_max: [55, 20], uv_index_max: [1.2, 3],
    sunrise: ["2026-12-08T08:12", "2026-12-09T08:13"], sunset: ["2026-12-08T16:58", "2026-12-09T16:58"] } });
  assert.equal(days.length, 2);
  assert.deepEqual([days[0].mm, days[0].gust, days[0].uv, days[0].sunrise], [3.2, 55, 1.2, "2026-12-08T08:12"]);
  const old = daysOf({ daily: { time: ["2026-12-08"], weather_code: [0], temperature_2m_max: [10], temperature_2m_min: [4] } });
  assert.equal(old[0].rain, 0);
  assert.equal(old[0].wind, undefined);
  assert.deepEqual(daysOf(undefined), []);
});

test("barre de température : dans la plage de la semaine", () => {
  assert.deepEqual(rangeBar({ min: 0, max: 10 }, 0, 10), { left: 0, width: 100 });
  assert.deepEqual(rangeBar({ min: 5, max: 10 }, 0, 10), { left: 50, width: 50 });
  const flat = rangeBar({ min: 5, max: 5 }, 5, 5);
  assert.ok(flat.width >= 6 && flat.left + flat.width <= 100);
});

test("conseil : vent fort et soleil fort ajoutent une phrase, sans changer le reste", () => {
  assert.equal(extraAdvice({ wind: 10, gust: 20, uv: 2, max: 20 }), "");
  assert.match(advice({ code: 3, min: 5, max: 12, rain: 10, wind: 40, gust: 50 }).text, /Un peu frais.*coupe-vent/);
  assert.match(advice({ code: 3, min: 5, max: 12, rain: 10, wind: 20, gust: 75 }).text, /Rafales fortes/);
  assert.match(advice({ code: 0, min: 14, max: 22, rain: 0, uv: 7 }).text, /Temps agréable.*crème/);
  assert.doesNotMatch(advice({ code: 0, min: 2, max: 8, rain: 0, uv: 7 }).text, /crème/);  // UV fort mais il fait froid
  assert.doesNotMatch(advice({ code: 95, min: 14, max: 22, rain: 90, gust: 90 }).text, /Rafales/);  // l'orage prime
  assert.equal(advice({ code: 0, min: 14, max: 22, rain: 0 }).text, "Temps agréable, bonne journée !");  // ancienne prévision, sans vent ni UV
});
