"use strict";

const $ = (selector) => document.querySelector(selector);
const headers = { "Content-Type": "application/json", "X-Aquaris": "1" };

async function request(path, options = {}) {
  const response = await fetch(path, options);
  const data = await response.json();
  if (!response.ok) throw new Error(data.error || "Setup request failed");
  return data;
}

function setStatus(message, isError = false) {
  $("#setup-status").textContent = message;
  $("#setup-status").style.color = isError ? "var(--danger)" : "var(--muted)";
}

$("#setup-timezone").value = String(-new Date().getTimezoneOffset());

$("#scan-wifi").addEventListener("click", async () => {
  const button = $("#scan-wifi");
  button.disabled = true;
  setStatus("Scanning nearby 2.4 GHz networks…");
  try {
    const data = await request("/api/wifi/scan");
    const list = $("#network-list");
    list.replaceChildren(...data.networks.map((network) => {
      const option = document.createElement("button");
      option.type = "button";
      const strength = network.rssi > -60 ? "Strong" : network.rssi > -75 ? "Fair" : "Weak";
      const name = document.createElement("span");
      name.textContent = network.ssid;
      const detail = document.createElement("small");
      detail.textContent = `${network.secure ? "Locked" : "Open"} · ${strength}`;
      option.append(name, detail);
      option.addEventListener("click", () => {
        $("#setup-ssid").value = network.ssid;
        list.hidden = true;
      });
      return option;
    }));
    list.hidden = false;
    setStatus("Select a network, then enter its password.");
  } catch (error) { setStatus(error.message, true); }
  finally { button.disabled = false; }
});

$("#setup-form").addEventListener("submit", async (event) => {
  event.preventDefault();
  const button = $("#setup-submit");
  button.disabled = true;
  setStatus("Saving to this device…");
  const payload = {
    ssid: $("#setup-ssid").value.trim(),
    password: $("#setup-wifi-password").value,
    adminPassword: $("#setup-admin-password").value,
    timezoneOffsetMinutes: Number($("#setup-timezone").value),
  };
  try {
    const data = await request("/api/wifi", { method: "POST", headers, body: JSON.stringify(payload) });
    setStatus(`${data.message} Rejoin your normal Wi-Fi, then open http://aquaris.local`);
  } catch (error) {
    setStatus(error.message, true);
    button.disabled = false;
  }
});
