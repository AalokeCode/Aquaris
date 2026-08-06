"use strict";

const $ = (selector) => document.querySelector(selector);
const $$ = (selector) => [...document.querySelectorAll(selector)];
const csrfHeaders = { "Content-Type": "application/json", "X-Aquaris": "1" };
let latestSettings = null;
let toastTimer = 0;
let historyTick = 0;
let pollInFlight = false;

async function api(path, options = {}) {
  const response = await fetch(path, options);
  let data = {};
  try { data = await response.json(); } catch (_) { /* Empty response. */ }
  if (!response.ok) throw new Error(data.error || `Request failed (${response.status})`);
  return data;
}

function toast(message, isError = false) {
  const node = $("#toast");
  node.textContent = message;
  node.hidden = false;
  node.dataset.kind = isError ? "error" : "success";
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => { node.hidden = true; }, 3600);
}

function formatMoment(epoch, fallback = "Not yet") {
  if (!epoch) return fallback;
  return new Intl.DateTimeFormat(undefined, { month: "short", day: "numeric", hour: "numeric", minute: "2-digit" }).format(new Date(epoch * 1000));
}

function formatDuration(seconds) {
  if (seconds < 60) return `${seconds}s`;
  const days = Math.floor(seconds / 86400);
  const hours = Math.floor((seconds % 86400) / 3600);
  const minutes = Math.floor((seconds % 3600) / 60);
  return [days && `${days}d`, hours && `${hours}h`, minutes && `${minutes}m`].filter(Boolean).join(" ");
}

function conditionFor(status) {
  if (status.sensor.fault) return ["Reading unavailable", "The system will not auto-water until a valid probe reading returns."];
  if (!status.lastRead) return ["Waiting for the soil", "Take a reading to establish the current condition."];
  const difference = status.moisture.percent - status.moisture.threshold;
  if (difference < 0) return ["Thirsty soil", `${Math.abs(difference).toFixed(0)} points below the watering threshold.`];
  if (difference < 12) return ["Comfortably moist", "Close to the threshold, but no water is needed yet."];
  return ["Well hydrated", "Safely above the automatic watering threshold."];
}

function renderStatus(status) {
  const online = status.wifi.connected;
  $("#connection-dot").classList.toggle("is-online", online);
  $("#connection-label").textContent = online ? "Local · online" : "Access point mode";
  $("#brand-name").textContent = status.deviceName;

  const percent = Math.round(status.moisture.percent || 0);
  $("#moisture-value").textContent = status.lastRead ? percent : "n/a";
  $("#moisture-gauge").style.setProperty("--moisture", status.lastRead ? percent : 0);
  $("#raw-value").textContent = status.lastRead ? status.moisture.raw : "n/a";
  $("#threshold-value").textContent = Math.round(status.moisture.threshold);
  $("#last-read").textContent = formatMoment(status.lastRead);
  const [label, detail] = conditionFor(status);
  $("#condition-label").textContent = label;
  $("#condition-detail").textContent = detail;
  const soilState = status.sensor.fault
    ? "fault"
    : !status.lastRead
      ? "waiting"
      : percent < status.moisture.threshold
        ? "dry"
        : "healthy";
  $("#soil-health-pill").dataset.state = soilState;
  $("#soil-health-pill").textContent = status.sensor.fault
    ? "Fault"
    : !status.lastRead
      ? "Waiting"
      : percent < status.moisture.threshold
        ? "Dry"
        : "Healthy";

  $("#fault-banner").hidden = !status.sensor.fault;
  if (status.sensor.fault) {
    $("#fault-message").textContent = status.sensor.faultType === "open"
      ? "The probe appears disconnected. Inspect A0, GPIO4, and ground."
      : "The sensor input appears shorted. Disconnect power and inspect the wiring.";
  }

  const climate = status.climate || {};
  $("#temperature-value").textContent = climate.valid ? Number(climate.temperatureC).toFixed(1) : "n/a";
  const climateState = climate.fault ? "fault" : climate.valid ? "healthy" : "waiting";
  $("#climate-dot").dataset.state = climateState;
  $("#climate-dot").setAttribute("aria-label", `Temperature sensor ${climateState}`);
  $("#climate-status").textContent = climate.fault
    ? "DS18B20 read failed. Check D5, 3.3V, ground, and the 4.7k pull-up."
    : climate.valid
      ? `Updated ${climate.ageSec || 0} seconds ago · sampled every 10 seconds`
      : "Waiting for the first DS18B20 sample.";

  const running = status.pumpRunning;
  $("#pump-label").textContent = running ? "Pump is running" : "Pump is off";
  $("#pump-icon").classList.toggle("is-running", running);
  $("#state-detail").textContent = ({
    idle: status.autoWatering ? "Automatic plan is active" : "Automatic watering is paused",
    reading: "Taking a soil reading",
    watering: `Dose ${Math.max(1, status.cycle + 1)} of ${status.maxCycles}`,
    soaking: "Waiting before the next reading",
    fault: "Safety hold: check the sensor",
  })[status.state] || status.state;
  $("#water-now").hidden = running;
  $("#water-now").disabled = status.state !== "idle";
  $("#stop-watering").hidden = status.state === "idle";
  $("#dose-label").textContent = `${latestSettings?.durationSec || 10} second dose`;

  $("#wifi-name").textContent = status.wifi.ssid || "Not connected";
  $("#wifi-rssi").textContent = status.wifi.connected ? `${status.wifi.rssi} dBm` : "Setup AP active";
  $("#ip-address").textContent = status.wifi.ip || "192.168.4.1";
  $("#uptime").textContent = formatDuration(status.uptimeSec);
  $("#free-heap").textContent = `${Math.round(status.system.freeHeap / 1024)} KB`;
  $("#clock-state").textContent = status.timeSynced ? "Synchronized" : "Needs sync";
  $("#firmware-version").textContent = `v${status.system.firmware}`;

  if (!status.timeSynced) syncBrowserTime();
}

async function syncBrowserTime() {
  const epoch = Math.floor(Date.now() / 1000);
  if (epoch < 1704067200) return;
  try {
    await api("/api/time", { method: "POST", headers: csrfHeaders, body: JSON.stringify({ epoch }) });
  } catch (_) { /* NTP can retry later. */ }
}

function minutesToTime(minutes) {
  const hour = Math.floor(minutes / 60).toString().padStart(2, "0");
  const minute = (minutes % 60).toString().padStart(2, "0");
  return `${hour}:${minute}`;
}

function timeToMinutes(value) {
  const [hour, minute] = value.split(":").map(Number);
  return hour * 60 + minute;
}

function renderSettings(settings) {
  latestSettings = settings;
  $("#auto-watering").checked = settings.autoWatering;
  $("#threshold").value = settings.threshold;
  $("#duration").value = settings.durationSec;
  $("#threshold-output").textContent = `${Math.round(settings.threshold)}%`;
  $("#duration-output").textContent = `${settings.durationSec} sec`;
  $("#schedule-1").value = minutesToTime(settings.schedule1Minute);
  $("#schedule-1-enabled").checked = settings.schedule1Enabled;
  $("#schedule-2").value = minutesToTime(settings.schedule2Minute);
  $("#schedule-2-enabled").checked = settings.schedule2Enabled;
  $("#timezone-offset").value = settings.timezoneOffsetMinutes;
  $("#dry-adc").value = settings.dryAdc;
  $("#wet-adc").value = settings.wetAdc;
  $("#read-interval").value = settings.sensorIntervalMinutes;
  $("#soak-minutes").value = settings.soakMinutes;
  $("#max-cycles").value = settings.maxCycles;
  $("#dose-label").textContent = `${settings.durationSec} second dose`;
}

function renderHistory(history) {
  const samples = history.samples || [];
  $("#sample-count").textContent = `${samples.length} reading${samples.length === 1 ? "" : "s"}`;
  const chart = $("#moisture-chart");
  $("#chart-empty").hidden = samples.length >= 2;
  chart.hidden = samples.length < 2;
  if (samples.length >= 2) {
    const points = samples.map((sample, index) => {
      const x = (index / (samples.length - 1)) * 600;
      const y = 170 - Math.max(0, Math.min(100, sample.percent)) * 1.6;
      return `${x.toFixed(1)},${y.toFixed(1)}`;
    }).join(" ");
    $("#chart-line").setAttribute("points", points);
  }

  const events = (history.events || []).slice(-7).reverse();
  const list = $("#activity-list");
  list.replaceChildren(...events.map((event) => {
    const item = document.createElement("li");
    item.textContent = event.message;
    const time = document.createElement("span");
    time.textContent = event.timestamp ? formatMoment(event.timestamp) : `${formatDuration(event.uptimeSec)} after boot`;
    item.append(time);
    return item;
  }));
  if (!events.length) {
    const empty = document.createElement("li");
    empty.textContent = "No activity recorded yet.";
    list.replaceChildren(empty);
  }
}

async function poll() {
  if (pollInFlight) return;
  pollInFlight = true;
  try {
    try {
      const status = await api("/api/status");
      renderStatus(status);
    } catch (error) {
      $("#connection-dot").classList.remove("is-online");
      $("#connection-label").textContent = "Reconnecting…";
      console.warn("Status refresh failed", error);
      return;
    }

    if (historyTick++ % 3 === 0) {
      try {
        renderHistory(await api("/api/history"));
      } catch (error) {
        console.warn("History refresh failed", error);
      }
    }
  } finally {
    pollInFlight = false;
  }
}

async function runAction(action, successMessage, button) {
  if (button) button.disabled = true;
  try {
    await api(`/api/actions/${action}`, { method: "POST", headers: csrfHeaders, body: "{}" });
    toast(successMessage);
    await poll();
  } catch (error) { toast(error.message, true); }
  finally { if (button) button.disabled = false; }
}

function bindNavigation() {
  $$(".tab").forEach((button) => button.addEventListener("click", () => {
    const page = button.dataset.page;
    $$(".tab").forEach((tab) => {
      const selected = tab === button;
      tab.classList.toggle("is-active", selected);
      selected ? tab.setAttribute("aria-current", "page") : tab.removeAttribute("aria-current");
    });
    $$(".page").forEach((section) => {
      const selected = section.id === page;
      section.classList.toggle("is-active", selected);
      section.hidden = !selected;
    });
    history.replaceState(null, "", `#${page}`);
  }));
  const initial = location.hash.slice(1);
  if (["overview", "settings", "system"].includes(initial)) $(`.tab[data-page="${initial}"]`).click();
}

function bindControls() {
  $("#water-now").addEventListener("click", (event) => runAction("water", "Watering started", event.currentTarget));
  $("#stop-watering").addEventListener("click", (event) => runAction("stop", "Pump stopped", event.currentTarget));
  $("#refresh-reading").addEventListener("click", (event) => runAction("read", "Fresh reading started", event.currentTarget));
  $("#threshold").addEventListener("input", (event) => { $("#threshold-output").textContent = `${event.target.value}%`; });
  $("#duration").addEventListener("input", (event) => { $("#duration-output").textContent = `${event.target.value} sec`; });

  $("#settings-form").addEventListener("submit", async (event) => {
    event.preventDefault();
    const submitters = $$('[form="settings-form"], #settings-form button[type="submit"]');
    submitters.forEach((button) => { button.disabled = true; });
    const payload = {
      deviceName: latestSettings.deviceName,
      threshold: Number($("#threshold").value),
      durationSec: Number($("#duration").value),
      autoWatering: $("#auto-watering").checked,
      schedule1Minute: timeToMinutes($("#schedule-1").value),
      schedule1Enabled: $("#schedule-1-enabled").checked,
      schedule2Minute: timeToMinutes($("#schedule-2").value),
      schedule2Enabled: $("#schedule-2-enabled").checked,
      timezoneOffsetMinutes: Number($("#timezone-offset").value),
      dryAdc: Number($("#dry-adc").value),
      wetAdc: Number($("#wet-adc").value),
      sensorIntervalMinutes: Number($("#read-interval").value),
      soakMinutes: Number($("#soak-minutes").value),
      maxCycles: Number($("#max-cycles").value),
    };
    try {
      await api("/api/settings", { method: "PUT", headers: csrfHeaders, body: JSON.stringify(payload) });
      latestSettings = { ...latestSettings, ...payload };
      toast("Watering plan saved");
    } catch (error) { toast(error.message, true); }
    finally { submitters.forEach((button) => { button.disabled = false; }); }
  });

  $("#restart-device").addEventListener("click", async () => {
    try {
      await api("/api/restart", { method: "POST", headers: csrfHeaders, body: "{}" });
      toast("Controller is restarting");
    } catch (error) { toast(error.message, true); }
  });
  $("#factory-reset").addEventListener("click", () => $("#reset-dialog").showModal());
  $("#confirm-reset").addEventListener("click", async (event) => {
    event.preventDefault();
    try {
      await api("/api/factory-reset", { method: "POST", headers: csrfHeaders, body: "{}" });
      $("#reset-dialog").close();
      toast("Settings erased; reconnect to the Aquaris access point");
    } catch (error) { toast(error.message, true); }
  });
}

async function start() {
  bindNavigation();
  bindControls();
  try { renderSettings(await api("/api/settings")); }
  catch (error) { toast(error.message, true); }
  await poll();
  setInterval(poll, 5000);
}

start();
