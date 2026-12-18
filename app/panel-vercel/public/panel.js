/* Tablero de solo lectura.
 * GET /api/state: { ok, state, received_at, age_s }
 *   state.temp_c / temp / temp_band, state.level_mm / level / level_band
 *   state.turb_counts / turb_band
 *   state.amb.temp_c / air, state.amb.co2_ppm / co2, state.amb.hum_pct
 *   state.set_c, state.auto, state.amb.set_c, state.amb.hum_set, state.amb.t_ext_c, state.amb.t_hat_c
 * Las consignas se muestran. El cambio solo lo hace la app en la red de casa.
 * Si el nodo ya manda la palabra, se muestra esa. Si no, se usan las mismas cotas
 * del sketch: vacío 130 mm, lleno 50 mm, agua adecuada 24–26 °C,
 * turbidez limpia desde 1415 cuentas, media 765–1414, turbia 764 o menos.
 * El aire no tiene cotas de la maqueta.
 */

const ONLINE_MAX_AGE_S = 60;
const POLL_MS = 3000;
const HIST_MAX = 90;
const TZ = "America/Santiago";
const DEMO = new URLSearchParams(location.search).get("demo") === "1";

const METRICAS = ["temp-agua", "distancia", "turbidez", "temp-aire", "co2", "humedad"];

const hist = Object.fromEntries(METRICAS.map((k) => [k, []]));
const minMax = Object.fromEntries(METRICAS.map((k) => [k, { min: null, max: null }]));

function $(id) {
  return document.getElementById(id);
}

function finito(v) {
  return typeof v === "number" && Number.isFinite(v);
}

function setText(id, text) {
  const el = $(id);
  if (el) el.textContent = text;
}

function lecturaTemp(celsius, estado) {
  if (estado !== "OK" || !finito(celsius) || celsius <= -900) return null;
  return celsius;
}

function lecturaDistM(mm, estado) {
  if (estado !== "OK" || !finito(mm) || mm < 0) return null;
  return mm / 1000;
}

function lecturaTurb(counts) {
  if (!finito(counts) || counts < 0) return null;
  return Math.round(counts);
}

function lecturaCo2(ppm, estado) {
  if (estado !== "OK" || !finito(ppm) || ppm < 0) return null;
  return Math.round(ppm);
}

function lecturaHum(pct) {
  if (!finito(pct) || pct < 0 || pct > 100) return null;
  return pct;
}

function fmtNum(v, dec) {
  if (v == null) return "—";
  return dec == null ? String(Math.round(v)) : v.toFixed(dec);
}

function hace(seg) {
  if (!finito(seg)) return "sin actualización";
  const s = Math.max(0, Math.round(seg));
  if (s < 60) return "hace " + s + " s";
  const m = Math.floor(s / 60);
  if (m < 60) return "hace " + m + " min";
  const h = Math.floor(m / 60);
  const rm = m % 60;
  if (h < 48) return rm ? "hace " + h + " h " + rm + " min" : "hace " + h + " h";
  return "hace " + Math.floor(h / 24) + " d";
}

const ETIQUETAS = {
  vacio: { texto: "Vacío", nivel: "precaucion" },
  medio: { texto: "Medio", nivel: "normal" },
  lleno: { texto: "Lleno", nivel: "normal" },
  fria: { texto: "Fría", nivel: "precaucion" },
  adecuada: { texto: "Adecuada", nivel: "normal" },
  caliente: { texto: "Caliente", nivel: "alerta" },
  limpia: { texto: "Limpia", nivel: "normal" },
  media: { texto: "Media", nivel: "precaucion" },
  turbia: { texto: "Turbia", nivel: "alerta" },
};

function palabraNodo(obj, clave) {
  if (!obj || !ETIQUETAS[obj[clave]]) return null;
  return obj[clave];
}

function bandaNivel(state) {
  const dicha = palabraNodo(state, "level_band");
  if (dicha) return dicha;
  const mm = state && state.level_mm;
  if (!finito(mm) || mm < 30) return null;
  if (mm <= 50) return "lleno";
  if (mm >= 130) return "vacio";
  return "medio";
}

function bandaAgua(state) {
  const dicha = palabraNodo(state, "temp_band");
  if (dicha) return dicha;
  const c = state && state.temp_c;
  if (!finito(c) || c <= -900) return null;
  if (c < 24) return "fria";
  if (c > 26) return "caliente";
  return "adecuada";
}

function bandaTurb(state) {
  const dicha = palabraNodo(state, "turb_band");
  if (dicha) return dicha;
  const n = state && state.turb_counts;
  if (!finito(n) || n < 50) return null;
  if (n >= 1415) return "limpia";
  if (n >= 765) return "media";
  return "turbia";
}

function badgeEtiqueta(codigo, hayLectura, sensorMal, pendiente) {
  if (sensorMal) return { texto: "Sensor no OK", nivel: "alerta" };
  if (!hayLectura) return { texto: "Sin dato", nivel: "neutro" };
  if (codigo && ETIQUETAS[codigo]) return ETIQUETAS[codigo];
  if (pendiente) return { texto: "Pendiente", nivel: "neutro" };
  return { texto: "Sin umbral", nivel: "neutro" };
}

function setBadge(id, info) {
  const el = $(id);
  if (!el) return;
  el.textContent = info.texto;
  el.setAttribute("data-nivel", info.nivel);
}

function setEstado(id, estado, texto) {
  const el = $(id);
  if (!el) return;
  el.setAttribute("data-estado", estado);
  const txt = el.querySelector(".texto");
  if (txt) txt.textContent = texto;
}

function empuja(id, valor, t) {
  if (valor == null) return;
  const arr = hist[id];
  arr.push({ t, v: valor });
  if (arr.length > HIST_MAX) arr.splice(0, arr.length - HIST_MAX);
  const mm = minMax[id];
  mm.min = mm.min == null ? valor : Math.min(mm.min, valor);
  mm.max = mm.max == null ? valor : Math.max(mm.max, valor);
}

function dibujaSpark(id, dec) {
  const svg = $("spark-" + id);
  if (!svg) return;
  while (svg.firstChild) svg.removeChild(svg.firstChild);
  const ns = "http://www.w3.org/2000/svg";
  const eje = document.createElementNS(ns, "path");
  eje.setAttribute("d", "M0 27H120");
  eje.setAttribute("class", "eje");
  svg.appendChild(eje);
  const pts = hist[id];
  const rango = $("rango-" + id);
  if (rango) {
    const mm = minMax[id];
    rango.textContent = mm.min == null ? "mín — · máx —" : "mín " + fmtNum(mm.min, dec) + " · máx " + fmtNum(mm.max, dec);
  }
  if (!pts || pts.length < 2) return;
  const ys = pts.map((p) => p.v);
  let lo = Math.min.apply(null, ys);
  let hi = Math.max.apply(null, ys);
  if (hi === lo) {
    lo -= 1;
    hi += 1;
  }
  const w = 120;
  const h = 26;
  const coords = pts.map((p, i) => {
    const x = pts.length === 1 ? 0 : (i / (pts.length - 1)) * w;
    const y = 2 + (h - 4) * (1 - (p.v - lo) / (hi - lo));
    return x.toFixed(1) + " " + y.toFixed(1);
  });
  const line = document.createElementNS(ns, "polyline");
  line.setAttribute("points", coords.join(" "));
  svg.appendChild(line);
}

function pintarMetrica(id, valor, dec, badge, unidadId, unidad) {
  setText(id, fmtNum(valor, dec));
  setBadge("badge-" + id, badge);
  if (unidadId && unidad) setText(unidadId, unidad);
  dibujaSpark(id, dec);
}

function ambDe(state) {
  return state && state.amb && typeof state.amb === "object" ? state.amb : null;
}

function encendido(v) {
  return v === 1 || v === true;
}

function bombaEncendida(state, rol) {
  if (!state || !state.roles || !Array.isArray(state.pumps)) return false;
  const idx = state.roles[rol];
  if (!finito(idx) || idx < 1 || idx > state.pumps.length) return false;
  return encendido(state.pumps[idx - 1]);
}

function textoModo(v) {
  if (v === 0 || v === false) return "Modo manual";
  if (v === 1 || v === true) return "Modo automático";
  return "Modo —";
}

function textoConsigna(v, unidad) {
  return finito(v) ? v.toFixed(1) + " " + unidad : "—";
}

function pintarConsignas(state, amb) {
  setText("consigna-agua", textoConsigna(state && state.set_c, "°C"));
  setText("modo-agua", textoModo(state && state.auto));
  setText("consigna-aire", textoConsigna(amb && amb.set_c, "°C"));
  setText("consigna-hum", textoConsigna(amb && amb.hum_set, "%"));
  setText("modo-aire", textoModo(amb && amb.auto));
  const ext = amb && finito(amb.t_ext_c) ? amb.t_ext_c.toFixed(1) + " °C" : "—";
  const hat = amb && finito(amb.t_hat_c) ? amb.t_hat_c.toFixed(1) + " °C" : "—";
  setText("cruce-aire", "Exterior " + ext + " · pronóstico " + hat);
}

function pintarActuadores(id, items) {
  const caja = $(id);
  if (!caja) return;
  while (caja.firstChild) caja.removeChild(caja.firstChild);
  const activos = items.filter((item) => item[1]);
  caja.hidden = activos.length === 0;
  activos.forEach((item) => {
    const fila = document.createElement("p");
    fila.className = "actuador";
    fila.textContent = item[0];
    caja.appendChild(fila);
  });
}

function acuaticoEnLinea(ageS, state) {
  return !!(state && state.node === "acuatico" && finito(ageS) && ageS <= ONLINE_MAX_AGE_S);
}

function ambientalEnLinea(ageS, state) {
  const amb = ambDe(state);
  if (!amb) return false;
  if (amb.link === "sin_enlace") return false;
  if (finito(amb.age_ms)) return amb.age_ms >= 0 && amb.age_ms <= ONLINE_MAX_AGE_S * 1000;
  return acuaticoEnLinea(ageS, state);
}

function render(data, opts) {
  const demo = !!(opts && opts.demo);
  const state = data && data.state && typeof data.state === "object" ? data.state : null;
  const ageS = data && finito(data.age_s) ? data.age_s : null;
  const t = Date.now();
  const onlineA = demo || acuaticoEnLinea(ageS, state);
  const onlineE = demo || ambientalEnLinea(ageS, state);
  const amb = ambDe(state);

  setEstado(
    "estado-acuatico",
    onlineA ? "en-linea" : state ? "fuera" : "esperando",
    onlineA ? "En línea · última actualización " + (demo ? "ahora" : hace(ageS)) : state ? "Fuera de línea · " + hace(ageS) : "Esperando datos del nodo…"
  );
  const ageAmb = amb && finito(amb.age_ms) ? amb.age_ms / 1000 : ageS;
  setEstado(
    "estado-ambiental",
    onlineE ? "en-linea" : amb ? "fuera" : "esperando",
    onlineE ? "En línea · última actualización " + (demo ? "ahora" : hace(ageAmb)) : amb ? "Fuera de línea · " + hace(ageAmb) : "Esperando datos del nodo…"
  );

  const tempAgua = state ? lecturaTemp(state.temp_c, state.temp) : null;
  const dist = state ? lecturaDistM(state.level_mm, state.level) : null;
  const turb = state ? lecturaTurb(state.turb_counts) : null;
  const tempAire = amb ? lecturaTemp(amb.temp_c, amb.air) : null;
  const co2 = amb ? lecturaCo2(amb.co2_ppm, amb.co2) : null;
  const hum = amb ? lecturaHum(amb.hum_pct) : null;

  if (tempAgua != null) empuja("temp-agua", tempAgua, t);
  if (dist != null) empuja("distancia", dist, t);
  if (turb != null) empuja("turbidez", turb, t);
  if (tempAire != null) empuja("temp-aire", tempAire, t);
  if (co2 != null) empuja("co2", co2, t);
  if (hum != null) empuja("humedad", hum, t);

  const aguaMal = tempAgua == null && state && state.temp && state.temp !== "OK";
  const nivelMal = dist == null && state && state.level && state.level !== "OK";
  const aireMal = tempAire == null && amb && amb.air && amb.air !== "OK";
  const co2Mal = co2 == null && amb && amb.co2 && amb.co2 !== "OK";
  pintarMetrica("temp-agua", tempAgua, 1, badgeEtiqueta(bandaAgua(state), tempAgua != null, aguaMal, false));
  pintarMetrica("distancia", dist, 2, badgeEtiqueta(bandaNivel(state), dist != null, nivelMal, false));
  pintarMetrica("turbidez", turb, null, badgeEtiqueta(bandaTurb(state), turb != null, false, true), "turbidez-unidad", "cuentas");
  pintarMetrica("temp-aire", tempAire, 1, badgeEtiqueta(null, tempAire != null, aireMal, false));
  pintarMetrica("co2", co2, null, badgeEtiqueta(null, co2 != null, co2Mal, false));
  pintarMetrica("humedad", hum, 1, badgeEtiqueta(null, hum != null, false, false));

  const filaHum = $("fila-humedad");
  if (filaHum) filaHum.hidden = hum == null && hist.humedad.length === 0;

  pintarActuadores("actuadores-estanque", [
    ["Bomba de filtro", bombaEncendida(state, "filter")],
    ["Bomba de llenado", bombaEncendida(state, "fill")],
    ["Bomba de vaciado", bombaEncendida(state, "drain")],
    ["Humidificador", !!(state && encendido(state.valve))],
  ]);
  pintarActuadores("actuadores-aire", [
    ["Ventilador de entrada", !!(amb && encendido(amb.fan))],
    ["Ventilador de extracción", !!(amb && encendido(amb.fan2))],
    ["Calentador", !!(amb && encendido(amb.heater))],
  ]);
  pintarConsignas(state, amb);

  const hayEstanque = tempAgua != null || dist != null || turb != null || hist["temp-agua"].length || hist.distancia.length || hist.turbidez.length;
  const hayAire = tempAire != null || co2 != null || hum != null || hist["temp-aire"].length || hist.co2.length || hist.humedad.length;
  $("metricas-estanque").parentElement.classList.toggle("sin-datos", !hayEstanque);
  $("metricas-aire").parentElement.classList.toggle("sin-datos", !hayAire);

  if (demo) {
    setText("refresco", "Demostración visual en este dispositivo");
    return;
  }
  if (data && data.received_at) {
    const cuando = new Date(data.received_at);
    const reloj = Number.isNaN(+cuando)
      ? ""
      : new Intl.DateTimeFormat("es-CL", { timeZone: TZ, hour: "2-digit", minute: "2-digit", second: "2-digit" }).format(cuando);
    setText("refresco", reloj ? "Última lectura recibida a las " + reloj + " (hora de Chile)" : "Última lectura recibida");
  } else {
    setText("refresco", "Aún no hay lecturas en el servidor");
  }
}

function demoTick() {
  const t = Date.now() / 1000;
  const water = 26.2 + Math.sin(t / 18) * 0.7 + Math.sin(t / 7) * 0.15;
  const dist = 0.18 + Math.sin(t / 25) * 0.02;
  const turb = 2100 + Math.sin(t / 14) * 180;
  const air = 22.4 + Math.sin(t / 20) * 0.5;
  const co2 = 820 + Math.sin(t / 16) * 90;
  const hum = 58 + Math.sin(t / 22) * 4;
  render({
    ok: true,
    age_s: 2,
    received_at: new Date().toISOString(),
    state: {
      node: "acuatico",
      temp_c: water,
      temp: "OK",
      level_mm: dist * 1000,
      level: "OK",
      turb_counts: turb,
      set_c: 25,
      auto: 1,
      pumps: [0, 0, 0],
      valve: 0,
      roles: { fill: 2, filter: 1, drain: 3 },
      amb: {
        node: "ambiental",
        temp_c: air,
        air: "OK",
        co2_ppm: co2,
        co2: "OK",
        hum_pct: hum,
        set_c: 27,
        hum_set: 40,
        auto: 1,
        t_ext_c: 16.2,
        t_hat_c: 26.4,
        fan: 0,
        fan2: 0,
        heater: 0,
        link: "ok",
        age_ms: 800,
      },
    },
  }, { demo: true });
}

async function refresh() {
  try {
    const res = await fetch("/api/state", { cache: "no-store" });
    if (!res.ok) {
      setText("refresco", "No se pudo consultar el estado");
      return;
    }
    render(await res.json());
  } catch {
    setText("refresco", "Sin conexión con el tablero");
  }
}

function arrancar() {
  const aviso = $("demo-aviso");
  if (DEMO) {
    if (aviso) {
      aviso.hidden = false;
      aviso.setAttribute("data-on", "1");
    }
    demoTick();
    setInterval(demoTick, POLL_MS);
    return;
  }
  refresh();
  setInterval(() => {
    if (!document.hidden) refresh();
  }, POLL_MS);
  document.addEventListener("visibilitychange", () => {
    if (!document.hidden) refresh();
  });
}

arrancar();
