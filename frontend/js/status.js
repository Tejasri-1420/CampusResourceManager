// frontend/js/status.js
// Calls GET /api/health on the C++ server and shows the result.
import { apiRequest } from "./api.js";

const badge = document.getElementById("status-badge");
const details = document.getElementById("status-details");
const errorText = document.getElementById("status-error");

function cppLabel(value) {
  const known = { 201703: "C++17", 202002: "C++20", 202302: "C++23" };
  return known[value] ? `${known[value]} (${value})` : String(value);
}

async function checkHealth() {
  badge.textContent = "Checking…";
  badge.className = "badge";
  try {
    const health = await apiRequest("/api/health");
    document.getElementById("service").textContent = health.service;
    document.getElementById("version").textContent = health.version;
    document.getElementById("sqlite").textContent = health.sqliteVersion;
    document.getElementById("cpp").textContent = cppLabel(health.cppStandard);
    const db = health.database;
    document.getElementById("database").textContent =
      `schema v${db.schemaVersion} · ${db.users} users · ${db.labs} labs · ${db.equipment} equipment items`;
    details.hidden = false;
    errorText.hidden = true;
    badge.textContent = "Backend online";
    badge.className = "badge success";
  } catch (err) {
    details.hidden = true;
    errorText.hidden = false;
    errorText.textContent = `Could not reach the C++ backend: ${err.message}`;
    badge.textContent = "Offline";
    badge.className = "badge danger";
  }
}

document.getElementById("refresh-btn").addEventListener("click", checkHealth);
checkHealth();
