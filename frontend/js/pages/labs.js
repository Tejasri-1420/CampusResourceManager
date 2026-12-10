// frontend/js/pages/labs.js
// Module 3 (laboratories): lab cards, a 7-day schedule per lab
// (GET /api/labs/{id}/schedule) and, for admins, add / edit / delete.
import { api } from "../api.js";
import { initPage, pageHeader } from "../layout.js";
import { h, icon, badge, emptyState, loadingState, errorState, toast, confirmAction, noAccess,
         parseServerDate, formatDate, formatTime, isoDate, emitDataChanged, onDataChanged } from "../dom.js";
import { reserveLabDialog, labFormDialog } from "../dialogs.js";

const page = await initPage({ title: "Laboratories", active: "labs" });
const canReserve = page.can("RESERVE_LAB");
const canManage = page.can("MANAGE_LABS");

let labs = [];
let selectedLabId = null;
let weekStart = startOfDay(new Date());

if (!page.can("VIEW_LABS")) {
  page.content.append(noAccess("view laboratories"));
} else {
  render();
}

function startOfDay(date) { const d = new Date(date); d.setHours(0, 0, 0, 0); return d; }
function addDays(date, days) { const d = new Date(date); d.setDate(d.getDate() + days); return d; }

function render() {
  const showInactive = h("input", { type: "checkbox" });
  const grid = h("div", { class: "card-body" }, loadingState());
  const schedule = h("section", { class: "card" });

  page.content.append(
    pageHeader("Laboratories", "Opening hours, capacity and what's booked this week.",
      canReserve ? h("button", { class: "btn", onClick: async () => {
        if (await reserveLabDialog(labs.filter((l) => l.active), selectedLabId)) { toast("Lab reserved"); emitDataChanged(); }
      } }, icon("calendar"), "Reserve a lab") : null,
      canManage ? h("button", { class: "btn primary", onClick: async () => {
        const lab = await labFormDialog();
        if (lab) { toast(`${lab.code} added`); emitDataChanged(); }
      } }, icon("plus"), "Add lab") : null),
    h("section", { class: "card" },
      canManage ? h("div", { class: "toolbar" }, h("label", { class: "checkbox small" }, showInactive, "Show inactive labs")) : null,
      grid),
    h("div", { class: "grid" }, schedule));

  async function loadLabs() {
    grid.replaceChildren(loadingState());
    try {
      ({ labs } = await api.get(`/api/labs${showInactive.checked ? "?includeInactive=1" : ""}`));
      if (!labs.length) { grid.replaceChildren(emptyState("flask", "No laboratories yet", canManage ? "Add the first lab." : "")); return; }
      if (!labs.some((l) => l.id === selectedLabId)) selectedLabId = labs[0].id;
      grid.replaceChildren(h("div", { class: "lab-grid" }, labs.map(labCard)));
      loadSchedule(schedule);
    } catch (error) {
      grid.replaceChildren(errorState(error, loadLabs));
    }
  }
  showInactive.addEventListener("change", loadLabs);
  onDataChanged(loadLabs);
  loadLabs();

  function labCard(lab) {
    return h("article", { class: `card lab-card ${lab.active ? "" : "inactive"}` },
      h("div", { class: "card-header-row user-chip" },
        h("div", { class: "stat-icon" }, icon("flask")),
        h("div", { class: "grow" }, h("h2", {}, lab.code), h("div", { class: "muted small" }, lab.name)),
        lab.active ? null : badge("RETIRED", "Inactive")),
      h("div", { class: "facts" },
        h("span", {}, icon("users"), `${lab.capacity} seats`),
        h("span", {}, icon("clock"), `${lab.openTime}–${lab.closeTime}`),
        h("span", {}, icon("layers"), lab.building || "–")),
      h("div", { class: "btn-row" },
        h("button", { class: `btn sm ${lab.id === selectedLabId ? "primary" : ""}`, onClick: () => {
          selectedLabId = lab.id;
          grid.querySelectorAll(".lab-card .btn.primary").forEach((b) => b.classList.remove("primary"));
          loadSchedule(schedule);
          grid.replaceChildren(h("div", { class: "lab-grid" }, labs.map(labCard)));
          schedule.scrollIntoView({ behavior: "smooth", block: "start" });
        } }, icon("calendar"), "Schedule"),
        canReserve && lab.active ? h("button", { class: "btn sm", onClick: async () => {
          if (await reserveLabDialog([lab], lab.id)) { toast("Lab reserved"); emitDataChanged(); }
        } }, "Reserve") : null,
        canManage ? h("button", { class: "btn sm", onClick: async () => {
          if (await labFormDialog(lab)) { toast("Saved"); emitDataChanged(); }
        } }, "Edit") : null,
        canManage ? h("button", { class: "btn sm danger", "aria-label": `Delete ${lab.code}`, onClick: async () => {
          if (!await confirmAction(`Delete ${lab.code}?`,
            "Labs that still hold equipment or have bookings cannot be deleted. Deactivate them instead.", "Delete", "danger")) return;
          try { await api.del(`/api/labs/${lab.id}`); toast("Lab deleted"); emitDataChanged(); }
          catch (error) { toast(error.message, "error"); }
        } }, icon("x")) : null));
  }
}

async function loadSchedule(container) {
  const lab = labs.find((l) => l.id === selectedLabId);
  if (!lab) { container.replaceChildren(); return; }
  const title = h("h2", {}, icon("calendar"), `${lab.code} · week of ${formatDate(weekStart)}`);
  const nav = h("div", { class: "btn-row" },
    h("button", { class: "btn sm", onClick: () => { weekStart = addDays(weekStart, -7); loadSchedule(container); } }, "← Previous"),
    h("button", { class: "btn sm", onClick: () => { weekStart = startOfDay(new Date()); loadSchedule(container); } }, "Today"),
    h("button", { class: "btn sm", onClick: () => { weekStart = addDays(weekStart, 7); loadSchedule(container); } }, "Next →"));
  const body = h("div", { class: "card-body" }, loadingState());
  container.replaceChildren(h("div", { class: "card-header" }, title, nav), body);

  try {
    const { bookings } = await api.get(`/api/labs/${lab.id}/schedule?from=${isoDate(weekStart)}&days=7`);
    const today = startOfDay(new Date()).getTime();
    const days = Array.from({ length: 7 }, (_, i) => addDays(weekStart, i));
    body.replaceChildren(h("div", { class: "schedule" }, days.map((day) => {
      const next = addDays(day, 1);
      const items = bookings.filter((b) => parseServerDate(b.start) < next && parseServerDate(b.end) > day);
      return h("div", { class: `schedule-day ${day.getTime() === today ? "today" : ""}` },
        h("h3", {}, formatDate(day)),
        items.length ? items.map((b) => h("div", { class: `slot ${b.status === "PENDING" ? "pending" : ""}` },
          h("strong", {}, `${formatTime(parseServerDate(b.start))}–${formatTime(parseServerDate(b.end))}`),
          b.userName, b.status === "PENDING" ? " (pending)" : "",
          b.purpose ? h("div", { class: "faint" }, b.purpose) : null))
          : h("div", { class: "faint small" }, "Free"));
    })), h("p", { class: "muted small" }, `Open ${lab.openTime}–${lab.closeTime} · blue = confirmed, amber = waiting for approval`));
  } catch (error) {
    body.replaceChildren(errorState(error, () => loadSchedule(container)));
  }
}
