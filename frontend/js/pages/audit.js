// frontend/js/pages/audit.js
// Module 8 (audit history): who did what, and when. Read-only by design:
// the C++ AuditLogRepository has no update/delete (protected inheritance) and
// database triggers block UPDATE/DELETE on audit_logs.
import { api } from "../api.js";
import { initPage, pageHeader } from "../layout.js";
import { h, icon, humanize, dataTable, emptyState, loadingState, errorState, formatDateTime, timeAgo, isoDate,
         noAccess } from "../dom.js";

const page = await initPage({ title: "Audit log", active: "audit" });

if (!page.can("VIEW_AUDIT_LOG")) {
  page.content.append(noAccess("view the audit log"));
} else {
  render();
}

// Group actions by their first word so the badge colour says what area it is.
const TONES = { LOGIN: "info", LOGOUT: "", USER: "accent", PASSWORD: "accent", BOOKING: "success",
                MAINTENANCE: "warning", EQUIPMENT: "info", LAB: "info", REPORT: "", DEMO: "", ADMIN: "accent", DATABASE: "" };

function render() {
  const search = h("input", { class: "input", type: "search", placeholder: "Filter by user, action or details…", "aria-label": "Filter" });
  const limit = h("select", { class: "input", "aria-label": "How many entries" },
    [50, 100, 200].map((n) => h("option", { value: String(n), selected: n === 100 }, `Last ${n}`)));
  const results = h("div", { class: "card-body flush" });
  const today = isoDate(new Date());
  const monthAgo = (() => { const d = new Date(); d.setDate(d.getDate() - 29); return isoDate(d); })();
  const exports = page.can("EXPORT_REPORTS") ? [
    h("a", { class: "btn", href: `/api/reports/audit/export?format=csv&from=${monthAgo}&to=${today}`, download: "" }, "Export 30 days (CSV)"),
    h("a", { class: "btn ghost", href: `/api/reports/audit/export?format=txt&from=${monthAgo}&to=${today}`, download: "" }, "TXT"),
  ] : [];

  page.content.append(
    pageHeader("Audit log", "Sensitive actions are recorded automatically and can never be edited or deleted.", ...exports),
    h("section", { class: "card" },
      h("div", { class: "toolbar" }, h("div", { class: "search" }, icon("search"), search), limit),
      results));

  let entries = [];
  async function load() {
    results.replaceChildren(loadingState());
    try {
      ({ entries } = await api.get(`/api/audit?limit=${limit.value}`));
      show();
    } catch (error) {
      results.replaceChildren(errorState(error, load));
    }
  }

  function show() {
    const needle = search.value.trim().toLowerCase();
    const visible = entries.filter((e) =>
      `${e.userName} ${e.action} ${e.entityType} ${e.details}`.toLowerCase().includes(needle));
    results.replaceChildren(dataTable([
      { label: "When", class: "nowrap", render: (e) => [h("div", {}, timeAgo(e.createdAt)), h("div", { class: "cell-sub" }, formatDateTime(e.createdAt))] },
      { label: "User", render: (e) => e.userName },
      { label: "Action", render: (e) => h("span", { class: `badge plain ${TONES[e.action.split("_")[0]] ?? ""}` }, humanize(e.action)) },
      { label: "Record", render: (e) => e.entityType ? `${humanize(e.entityType)}${e.entityId !== null ? ` #${e.entityId}` : ""}` : h("span", { class: "faint" }, "–") },
      { label: "Details", render: (e) => e.details || h("span", { class: "faint" }, "–") },
    ], visible, emptyState("shield", "No matching entries", "")));
  }

  search.addEventListener("input", show);
  limit.addEventListener("change", load);
  load();
}
