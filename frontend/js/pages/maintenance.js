// frontend/js/pages/maintenance.js
// Modules 5 & 6 (maintenance with priorities). Tabs map to the API scopes:
//   My reports   ?scope=mine       everyone who can report damage
//   Queue        ?scope=queue      VIEW_MAINTENANCE  (C++ priority_queue order: most urgent first)
//   My work      ?scope=worklist   technicians       (C++ std::list: in progress, then assigned)
//   History      ?scope=all        VIEW_MAINTENANCE
import { api } from "../api.js";
import { initPage, pageHeader } from "../layout.js";
import { h, icon, badge, dataTable, emptyState, loadingState, errorState, toast, tabs, timeAgo, formatDateTime,
         emitDataChanged, onDataChanged } from "../dom.js";
import { reportProblemDialog, resolveTicketDialog, assignTicketDialog } from "../dialogs.js";

const page = await initPage({ title: "Maintenance", active: "maintenance" });
const myId = page.user.id;
const isTechnician = page.user.role === "TECHNICIAN";
const canView = page.can("VIEW_MAINTENANCE");
const canWork = page.can("MANAGE_MAINTENANCE");
const isAdmin = page.can("MANAGE_USERS");

const TABS = [
  canView ? { id: "queue", label: "Open queue" } : null,
  isTechnician ? { id: "worklist", label: "My work" } : null,
  { id: "mine", label: "My reports" },
  canView ? { id: "all", label: "History" } : null,
].filter(Boolean);
let current = TABS[0].id;

const results = h("div", { class: "card-body flush" });
const tabBar = tabs(TABS, current, (id) => { current = id; load(); });

page.content.append(
  pageHeader("Maintenance", canView ? "Repair tickets, most urgent first." : "Problems you reported and their progress.",
    page.can("REPORT_DAMAGE") ? h("button", { class: "btn", onClick: async () => {
      const { equipment } = await api.get("/api/equipment");
      if (await reportProblemDialog(equipment)) { toast("Report sent to the technicians"); emitDataChanged(); }
    } }, icon("plus"), "Report a problem") : null,
    isTechnician ? h("button", { class: "btn primary", onClick: async () => {
      try {
        const { ticket } = await api.get("/api/maintenance/next");
        if (!ticket) { toast("No unassigned tickets right now"); return; }
        await api.put(`/api/maintenance/${ticket.id}/accept`);
        toast(`You took ticket #${ticket.id} (${ticket.priority.toLowerCase()})`);
        emitDataChanged();
      } catch (error) { toast(error.message, "error"); }
    } }, icon("play"), "Take next ticket") : null),
  h("section", { class: "card" }, h("div", { class: "toolbar" }, tabBar), results));

onDataChanged(() => load());
load();

async function load() {
  results.replaceChildren(loadingState());
  try {
    const { tickets } = await api.get(`/api/maintenance?scope=${current}`);
    results.replaceChildren(table(tickets));
  } catch (error) {
    results.replaceChildren(errorState(error, load));
  }
}

// Runs one action and refreshes everything; shows the server's message on failure.
const act = (label, run) => async (event) => {
  event.currentTarget.disabled = true;
  try { await run(); toast(label); }
  catch (error) { toast(error.message, "error"); }
  emitDataChanged();
};

function actions(t) {
  if (!canWork) return [];
  const mine = t.technicianId === myId;
  const open = ["OPEN", "ASSIGNED", "IN_PROGRESS"].includes(t.status);
  const buttons = [];
  if (isTechnician && t.status === "OPEN") {
    buttons.push(h("button", { class: "btn sm primary", onClick: act(`Accepted #${t.id}`, () => api.put(`/api/maintenance/${t.id}/accept`)) }, "Accept"));
  }
  if (isAdmin && open && t.status !== "IN_PROGRESS") {
    buttons.push(h("button", { class: "btn sm", onClick: async () => {
      const { users } = await api.get("/api/users?role=TECHNICIAN");
      if (await assignTicketDialog(t, users)) { toast(`Assigned #${t.id}`); emitDataChanged(); }
    } }, t.technicianId ? "Reassign" : "Assign"));
  }
  if ((mine || isAdmin) && t.status === "ASSIGNED") {
    buttons.push(h("button", { class: "btn sm", onClick: act("Work started", () => api.put(`/api/maintenance/${t.id}/start`)) }, "Start"));
  }
  if ((mine || isAdmin) && (t.status === "ASSIGNED" || t.status === "IN_PROGRESS")) {
    buttons.push(h("button", { class: "btn sm success", onClick: async () => {
      if (await resolveTicketDialog(t)) { toast(`Ticket #${t.id} closed`); emitDataChanged(); }
    } }, "Close"));
  }
  if (open && t.priority !== "CRITICAL") {
    // Calls MaintenanceRequest::operator++ on the server.
    buttons.push(h("button", { class: "btn sm ghost", title: "Raise priority one level",
                               onClick: act(`Escalated #${t.id}`, () => api.put(`/api/maintenance/${t.id}/escalate`)) }, "Escalate"));
  }
  return buttons;
}

function table(tickets) {
  const closedView = current === "all" || current === "mine";
  return dataTable([
    { label: "#", render: (t) => h("span", { class: "mono muted" }, String(t.id)) },
    { label: "Equipment & problem", render: (t) => [h("div", { class: "cell-title" }, t.equipmentName),
        h("div", { class: "cell-sub" }, t.description)] },
    { label: "Priority", render: (t) => badge(t.priority) },
    { label: "Status", render: (t) => [badge(t.status),
        t.resolutionNote ? h("div", { class: "cell-sub" }, t.resolutionNote) : null] },
    { label: "Reported", render: (t) => [h("div", {}, t.reporterName),
        h("div", { class: "cell-sub", title: formatDateTime(t.reportedAt) }, timeAgo(t.reportedAt))] },
    { label: "Technician", render: (t) => t.technicianName || h("span", { class: "faint" }, "Unassigned") },
    closedView ? { label: "Closed", render: (t) => t.resolvedAt ? formatDateTime(t.resolvedAt) : h("span", { class: "faint" }, "–") } : null,
    { label: "", class: "cell-actions", render: actions },
  ].filter(Boolean), tickets, emptyState(current === "mine" ? "wrench" : "check",
    { queue: "The queue is empty", worklist: "Nothing assigned to you", mine: "You haven't reported anything", all: "No tickets yet" }[current],
    current === "worklist" ? "Take the next ticket from the queue." : ""));
}
