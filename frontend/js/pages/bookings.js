// frontend/js/pages/bookings.js
// Module 4 (bookings & approvals). Tabs map to the API's scopes:
//   My bookings       GET /api/bookings?scope=mine      (everyone)
//   Waiting for me    GET /api/bookings?scope=pending   (APPROVE_BOOKINGS)
//   All bookings      GET /api/bookings?scope=all       (VIEW_ALL_BOOKINGS)
// Open a tab directly with ?tab=pending or ?tab=all.
import { api } from "../api.js";
import { initPage, pageHeader } from "../layout.js";
import { h, icon, badge, dataTable, emptyState, loadingState, errorState, toast, confirmAction, tabs,
         formatRange, parseServerDate, timeAgo, emitDataChanged, onDataChanged } from "../dom.js";
import { reserveLabDialog, rejectBookingDialog } from "../dialogs.js";

const page = await initPage({ title: "Bookings", active: "bookings" });
const canApprove = page.can("APPROVE_BOOKINGS");
const canSeeAll = page.can("VIEW_ALL_BOOKINGS");
const myId = page.user.id;

const TABS = [
  { id: "mine", label: "My bookings" },
  canApprove ? { id: "pending", label: "Waiting for approval" } : null,
  canSeeAll ? { id: "all", label: "All bookings" } : null,
].filter(Boolean);

const requested = new URLSearchParams(location.search).get("tab");
let current = TABS.some((t) => t.id === requested) ? requested : "mine";

const statusFilter = h("select", { class: "input", "aria-label": "Status" },
  h("option", { value: "" }, "Any status"),
  ["PENDING", "APPROVED", "COMPLETED", "REJECTED", "CANCELLED"].map((s) => h("option", { value: s }, s.charAt(0) + s.slice(1).toLowerCase())));
const results = h("div", { class: "card-body flush" });
const tabBar = tabs(TABS, current, (id) => {
  current = id;
  history.replaceState(null, "", id === "mine" ? location.pathname : `?tab=${id}`);
  load();
});

page.content.append(
  pageHeader("Bookings", "Your requests and reservations; approvers also see what is waiting for them.",
    page.can("CREATE_EQUIPMENT_BOOKING") ? h("a", { class: "btn", href: "/pages/equipment.html" }, icon("box"), "Book equipment") : null,
    page.can("RESERVE_LAB") ? h("button", { class: "btn primary", onClick: async () => {
      const { labs } = await api.get("/api/labs");
      if (await reserveLabDialog(labs)) { toast("Lab reserved"); emitDataChanged(); }
    } }, icon("flask"), "Reserve a lab") : null),
  h("section", { class: "card" },
    h("div", { class: "toolbar" }, tabBar, h("div", { class: "spacer" }), statusFilter),
    results));

statusFilter.addEventListener("change", () => load());
onDataChanged(() => load());
load();

async function load() {
  results.replaceChildren(loadingState());
  try {
    const query = current === "all" && statusFilter.value ? `&status=${statusFilter.value}` : "";
    let { bookings } = await api.get(`/api/bookings?scope=${current}${query}`);
    if (current !== "all" && statusFilter.value) bookings = bookings.filter((b) => b.status === statusFilter.value);
    results.replaceChildren(table(bookings));
  } catch (error) {
    results.replaceChildren(errorState(error, load));
  }
}

const notStarted = (b) => parseServerDate(b.start) > new Date();

function actions(b) {
  const buttons = [];
  if (current === "pending") {
    buttons.push(
      h("button", { class: "btn sm success", onClick: async (event) => {
        event.currentTarget.disabled = true;
        try { await api.put(`/api/bookings/${b.id}/approve`, { note: "" }); toast(`Approved #${b.id}`); }
        catch (error) { toast(error.message, "error"); }
        emitDataChanged();
      } }, icon("check"), "Approve"),
      h("button", { class: "btn sm danger", onClick: async () => {
        if (await rejectBookingDialog(b)) { toast(`Rejected #${b.id}`); emitDataChanged(); }
      } }, "Reject"));
  }
  const mayCancel = (b.userId === myId || canSeeAll) &&
                    (b.status === "PENDING" || (b.status === "APPROVED" && notStarted(b)));
  if (mayCancel && current !== "pending") {
    buttons.push(h("button", { class: "btn sm ghost", onClick: async () => {
      const someoneElse = b.userId !== myId;
      if (!await confirmAction(`Cancel booking #${b.id}?`,
        `${b.resourceName}, ${formatRange(b.start, b.end)}${someoneElse ? `. ${b.userName} will be notified.` : ""}`,
        "Cancel booking", "danger")) return;
      try { await api.put(`/api/bookings/${b.id}/cancel`); toast("Booking cancelled"); emitDataChanged(); }
      catch (error) { toast(error.message, "error"); }
    } }, "Cancel"));
  }
  return buttons;
}

function table(bookings) {
  const showWho = current !== "mine";
  return dataTable([
    { label: "#", render: (b) => h("span", { class: "mono muted" }, String(b.id)) },
    { label: "Resource", render: (b) => h("div", { class: "user-chip" },
        h("div", { class: "stat-icon" }, icon(b.resourceType === "LAB" ? "flask" : "box")),
        h("div", {}, h("div", { class: "cell-title" }, b.resourceName),
          h("div", { class: "cell-sub" }, b.resourceType === "LAB" ? "Whole lab" : `${b.quantity} unit(s)`))) },
    showWho ? { label: "Requested by", render: (b) => [h("div", {}, b.userName), h("div", { class: "cell-sub" }, timeAgo(b.createdAt))] } : null,
    { label: "When", render: (b) => formatRange(b.start, b.end) },
    { label: "Purpose", render: (b) => b.purpose || h("span", { class: "faint" }, "–") },
    { label: "Status", render: (b) => [badge(b.status),
        b.decisionNote ? h("div", { class: "cell-sub" }, `${b.decidedByName ? `${b.decidedByName}: ` : ""}${b.decisionNote}`) : null] },
    { label: "", class: "cell-actions", render: actions },
  ].filter(Boolean), bookings, emptyState("calendar",
    current === "pending" ? "Nothing waiting for approval" : "No bookings here",
    current === "mine" ? "Book equipment or reserve a lab to get started." : ""));
}
