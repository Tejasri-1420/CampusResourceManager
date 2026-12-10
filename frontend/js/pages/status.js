// frontend/js/pages/status.js
// Public system-status page (no login): GET /api/health.
import { api } from "../api.js";
import { h, icon, badge, errorState, loadingState } from "../dom.js";

const body = h("div", { class: "card-body" }, loadingState());
document.body.replaceChildren(
  h("main", { class: "auth-main" },
    h("div", { class: "card auth-card" },
      h("div", { class: "card-header" }, h("h2", {}, icon("activity"), "System status"),
        h("a", { href: "/pages/login.html", class: "btn sm" }, "Sign in")),
      body)));

async function load() {
  body.replaceChildren(loadingState());
  try {
    const health = await api.get("/api/health", { redirectOn401: false });
    const row = (label, value) => h("div", { class: "list-item" }, h("span", { class: "grow muted" }, label), h("span", { class: "mono" }, value));
    body.replaceChildren(
      h("div", { class: "btn-row" }, badge("AVAILABLE", "Backend online")),
      h("ul", { class: "list" },
        row("Version", health.version), row("SQLite", health.sqliteVersion),
        row("C++ standard", health.cppStandard === 201703 ? "C++17" : String(health.cppStandard)),
        row("Database", `schema v${health.database.schemaVersion} · ${health.database.users} users · ${health.database.labs} labs · ${health.database.equipment} equipment`)));
  } catch (error) {
    body.replaceChildren(errorState(error, load));
  }
}
load();
