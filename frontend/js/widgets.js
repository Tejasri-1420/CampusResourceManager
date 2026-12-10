// frontend/js/widgets.js
// Dashboard widgets. The SERVER decides which widgets a user gets
// (User::dashboardWidgets(), a C++ virtual function per role); this file
// only knows how to draw each one. Every widget loads its own data, so one
// failing request shows an error in that card instead of breaking the page.

import { api } from "./api.js";
import { h, icon, badge, humanize, formatRange, timeAgo, emptyState, loadingState, errorState, toast,
         confirmAction, parseServerDate, emitDataChanged, onDataChanged } from "./dom.js";
import { bookEquipmentDialog, reserveLabDialog, rejectBookingDialog, reportProblemDialog,
         resolveTicketDialog } from "./dialogs.js";
import { barChart, doughnutChart } from "./charts.js";

const isUpcoming = (booking) => parseServerDate(booking.end) > new Date();
const ACTIVE = new Set(["PENDING", "APPROVED"]);

// ------------------------------------------------------------- helpers

function listOf(items, renderItem) {
  return h("ul", { class: "list" }, items.map(renderItem));
}

function bookingItem(booking, actions = []) {
  return h("li", { class: "list-item" },
    h("div", { class: "stat-icon" }, icon(booking.resourceType === "LAB" ? "flask" : "box")),
    h("div", { class: "grow" },
      h("div", { class: "title" }, booking.resourceName,
        booking.resourceType === "EQUIPMENT" ? h("span", { class: "muted" }, ` × ${booking.quantity}`) : null),
      h("div", { class: "meta" }, formatRange(booking.start, booking.end),
        booking.decisionNote ? ` · “${booking.decisionNote}”` : "")),
    badge(booking.status), actions);
}

function ticketItem(ticket, actions = []) {
  return h("li", { class: "list-item" },
    h("div", { class: "grow" },
      h("div", { class: "title" }, `#${ticket.id} ${ticket.equipmentName}`),
      h("div", { class: "meta" }, ticket.description, " · ", timeAgo(ticket.reportedAt),
        ticket.technicianName ? ` · ${ticket.technicianName}` : "")),
    badge(ticket.priority), badge(ticket.status), actions);
}

function cancelButton(booking) {
  return h("button", { class: "btn sm ghost", onClick: async () => {
    if (!await confirmAction(`Cancel booking #${booking.id}?`, `${booking.resourceName}, ${formatRange(booking.start, booking.end)}`,
                             "Cancel booking", "danger")) return;
    try {
      await api.put(`/api/bookings/${booking.id}/cancel`);
      toast("Booking cancelled");
      emitDataChanged();
    } catch (error) { toast(error.message, "error"); }
  } }, "Cancel");
}

// ------------------------------------------------------------- registry
// name -> { title, icon, span (out of 12 columns), action?, render(ctx) }
// render() returns the card body. After a successful action, widgets call
// emitDataChanged(): EVERY widget on the page then reloads (see mountWidget).

export const WIDGETS = {
  // ======================================================== everyone
  notifications: {
    title: "Notifications", icon: "bell", span: 4,
    action: () => h("a", { class: "btn sm ghost", href: "/pages/notifications.html" }, "View all"),
    async render() {
      const { notifications } = await api.get("/api/notifications");
      if (!notifications.length) return emptyState("inbox", "All caught up", "Updates about your bookings and tickets appear here.");
      return listOf(notifications.slice(0, 5), (n) =>
        h("li", { class: `list-item ${n.read ? "" : "unread"}` },
          h("div", { class: "grow" }, h("div", { class: "small" }, n.message),
            h("div", { class: "meta" }, timeAgo(n.createdAt)))));
    },
  },

  // ========================================================= students
  "available-equipment": {
    title: "Available equipment", icon: "box", span: 8,
    action: () => h("a", { class: "btn sm ghost", href: "/pages/equipment.html" }, "Browse all"),
    async render() {
      const { equipment } = await api.get("/api/equipment");
      const free = equipment.filter((item) => item.bookable && item.availableNow > 0).slice(0, 6);
      if (!free.length) return emptyState("box", "Nothing free right now", "Check back later.");
      return listOf(free, (item) => h("li", { class: "list-item" },
        h("div", { class: "stat-icon success" }, icon("box")),
        h("div", { class: "grow" }, h("div", { class: "title" }, item.name),
          h("div", { class: "meta" }, `${item.category} · ${item.labName || "Store room"} · ${item.availableNow} of ${item.quantityTotal} free`)),
        h("button", { class: "btn sm primary", onClick: async () => {
          if (await bookEquipmentDialog(item)) { toast("Request sent, waiting for approval"); emitDataChanged(); }
        } }, "Book")));
    },
  },

  "my-bookings": {
    title: "My upcoming bookings", icon: "calendar", span: 6,
    action: () => h("a", { class: "btn sm ghost", href: "/pages/bookings.html" }, "All bookings"),
    async render() {
      const { bookings } = await api.get("/api/bookings?scope=mine");
      const upcoming = bookings.filter((b) => ACTIVE.has(b.status) && isUpcoming(b))
        .sort((a, b) => parseServerDate(a.start) - parseServerDate(b.start));
      if (!upcoming.length) return emptyState("calendar", "No upcoming bookings", "Book equipment to see it here.");
      return listOf(upcoming, (b) => bookingItem(b, cancelButton(b)));
    },
  },

  "my-damage-reports": {
    title: "My problem reports", icon: "wrench", span: 6,
    action: () => h("button", { class: "btn sm", onClick: async () => {
      const { equipment } = await api.get("/api/equipment");
      if (await reportProblemDialog(equipment)) { toast("Report sent to the technicians"); emitDataChanged(); }
    } }, icon("plus"), "Report a problem"),
    async render() {
      const { tickets } = await api.get("/api/maintenance?scope=mine");
      if (!tickets.length) return emptyState("wrench", "No reports yet", "Found something broken? Report it so it gets fixed.");
      return listOf(tickets.slice(0, 6), (t) => ticketItem(t));
    },
  },

  // ========================================================== faculty
  "pending-approvals": {
    title: "Requests waiting for you", icon: "check", span: 8,
    action: () => h("a", { class: "btn sm ghost", href: "/pages/bookings.html?tab=pending" }, "Open bookings"),
    async render() {
      const { bookings } = await api.get("/api/bookings?scope=pending");
      if (!bookings.length) return emptyState("check", "Nothing to approve", "New student requests will appear here.");
      return listOf(bookings, (b) => h("li", { class: "list-item" },
        h("div", { class: "avatar" }, icon(b.resourceType === "LAB" ? "flask" : "box")),
        h("div", { class: "grow" },
          h("div", { class: "title" }, `${b.userName} · ${b.resourceName}`,
            b.resourceType === "EQUIPMENT" ? h("span", { class: "muted" }, ` × ${b.quantity}`) : null),
          h("div", { class: "meta" }, formatRange(b.start, b.end), b.purpose ? ` · ${b.purpose}` : "")),
        h("div", { class: "btn-row" },
          h("button", { class: "btn sm success", onClick: async (event) => {
            event.currentTarget.disabled = true;
            try {
              await api.put(`/api/bookings/${b.id}/approve`, { note: "" });
              toast(`Approved request #${b.id}`);
              emitDataChanged();
            } catch (error) { toast(error.message, "error"); emitDataChanged(); }
          } }, icon("check"), "Approve"),
          h("button", { class: "btn sm danger", onClick: async () => {
            if (await rejectBookingDialog(b)) { toast(`Rejected request #${b.id}`); emitDataChanged(); }
          } }, "Reject"))));
    },
  },

  "lab-reservations": {
    title: "My lab reservations", icon: "flask", span: 4,
    action: () => h("button", { class: "btn sm", onClick: async () => {
      const { labs } = await api.get("/api/labs");
      if (await reserveLabDialog(labs)) { toast("Lab reserved"); emitDataChanged(); }
    } }, icon("plus"), "Reserve"),
    async render() {
      const { bookings } = await api.get("/api/bookings?scope=mine");
      const labs = bookings.filter((b) => b.resourceType === "LAB" && ACTIVE.has(b.status) && isUpcoming(b));
      if (!labs.length) return emptyState("flask", "No lab reservations", "Reserve a lab for a practical class.");
      return listOf(labs, (b) => bookingItem(b, cancelButton(b)));
    },
  },

  // ======================================================= technicians
  "maintenance-queue": {
    title: "Maintenance queue", icon: "activity", span: 8,
    action: () => h("button", { class: "btn sm primary", onClick: async () => {
      try {
        const { ticket } = await api.get("/api/maintenance/next");
        if (!ticket) { toast("No unassigned tickets. Nice work!"); return; }
        await api.put(`/api/maintenance/${ticket.id}/accept`);
        toast(`You took ticket #${ticket.id} (${ticket.priority.toLowerCase()})`);
        emitDataChanged();
      } catch (error) { toast(error.message, "error"); }
    } }, icon("play"), "Take next ticket"),
    async render() {
      const { tickets } = await api.get("/api/maintenance?scope=queue");
      if (!tickets.length) return emptyState("check", "Queue is empty", "No open maintenance requests.");
      return listOf(tickets, (t) => ticketItem(t, t.status === "OPEN"
        ? h("button", { class: "btn sm", onClick: async () => {
            try { await api.put(`/api/maintenance/${t.id}/accept`); toast(`Accepted ticket #${t.id}`); emitDataChanged(); }
            catch (error) { toast(error.message, "error"); }
          } }, "Accept")
        : null));
    },
  },

  "assigned-tickets": {
    title: "My work list", icon: "wrench", span: 4,
    async render() {
      const { tickets } = await api.get("/api/maintenance?scope=worklist");
      if (!tickets.length) return emptyState("wrench", "Nothing assigned", "Take a ticket from the queue.");
      return listOf(tickets, (t) => ticketItem(t, t.status === "ASSIGNED"
        ? h("button", { class: "btn sm", onClick: async () => {
            try { await api.put(`/api/maintenance/${t.id}/start`); toast("Work started"); emitDataChanged(); }
            catch (error) { toast(error.message, "error"); }
          } }, "Start")
        : h("button", { class: "btn sm success", onClick: async () => {
            if (await resolveTicketDialog(t)) { toast(`Ticket #${t.id} closed`); emitDataChanged(); }
          } }, "Close")));
    },
  },

  "equipment-under-maintenance": {
    title: "Out of service", icon: "alert", span: 12,
    action: () => h("a", { class: "btn sm ghost", href: "/pages/maintenance.html" }, "Maintenance"),
    async render() {
      const { equipment } = await api.get("/api/equipment");
      const out = equipment.filter((item) => item.status === "UNDER_MAINTENANCE" || item.status === "DAMAGED");
      if (!out.length) return emptyState("check", "Everything is in service", "");
      return listOf(out, (item) => h("li", { class: "list-item" },
        h("div", { class: "grow" }, h("div", { class: "title" }, `${item.name} (${item.assetTag})`),
          h("div", { class: "meta" }, `${item.labName || "Store room"}${item.conditionNote ? ` · ${item.conditionNote}` : ""}`)),
        badge(item.status)));
    },
  },

  // ============================================================ admins
  "system-summary": {
    title: "System overview", icon: "dashboard", span: 12,
    async render() {
      const summary = await api.get("/api/reports/summary");
      const eq = summary.equipment.byStatus;
      const count = (map, ...keys) => keys.reduce((total, key) => total + (map[key] ?? 0), 0);
      const stat = (iconName, tone, value, label) => h("div", { class: "stat" },
        h("div", { class: `stat-icon ${tone}` }, icon(iconName)),
        h("div", {}, h("div", { class: "stat-value" }, String(value)), h("div", { class: "stat-label" }, label)));
      return h("div", { class: "stats" },
        stat("flask", "", `${summary.labs.active}/${summary.labs.total}`, "Active labs"),
        stat("box", "info", summary.equipment.items, `Equipment types · ${summary.equipment.units} units`),
        stat("check", "success", count(eq, "AVAILABLE"), "Available now"),
        stat("calendar", "", count(eq, "BOOKED"), "Fully booked now"),
        stat("wrench", "warning", count(eq, "UNDER_MAINTENANCE", "DAMAGED"), "Out of service"),
        stat("clock", "warning", count(summary.bookings.byStatus, "PENDING"), "Pending approvals"),
        stat("alert", "danger", count(summary.maintenance.byStatus, "OPEN", "ASSIGNED", "IN_PROGRESS"), "Open tickets"),
        stat("users", "info", count(summary.users.byRole, "STUDENT", "FACULTY", "TECHNICIAN", "ADMIN"), "Users"));
    },
  },

  "utilization-chart": {
    title: "Lab utilization · last 30 days", icon: "chart", span: 8,
    async render() {
      const { labs } = await api.get("/api/reports/lab-utilization?days=30");
      if (!labs.length) return emptyState("flask", "No active labs", "");
      const box = h("div", { class: "chart-box" });
      await barChart(box, labs.map((lab) => lab.code), labs.map((lab) => Number(lab.percent.toFixed(1))),
                     { suffix: "%", max: 100, label: "Booked share of opening hours" });
      return box;
    },
  },

  "maintenance-stats": {
    title: "Open tickets by priority", icon: "wrench", span: 4,
    async render() {
      const summary = await api.get("/api/reports/summary");
      const order = ["CRITICAL", "HIGH", "MEDIUM", "LOW"];
      const values = order.map((p) => summary.maintenance.openByPriority[p] ?? 0);
      if (values.every((v) => v === 0)) return emptyState("check", "No open tickets", "");
      const box = h("div", { class: "chart-box" });
      await doughnutChart(box, order.map(humanize), values);
      return box;
    },
  },

  "recent-activity": {
    title: "Recent activity", icon: "activity", span: 12,
    async render() {
      const { entries } = await api.get("/api/audit?limit=10");
      if (!entries.length) return emptyState("activity", "No activity yet", "");
      return h("div", {}, entries.map((entry) => h("div", { class: "timeline-item" },
        h("span", { class: "timeline-dot" }),
        h("div", { class: "grow" },
          h("div", {}, h("strong", {}, entry.userName), " · ", humanize(entry.action),
            entry.entityType ? h("span", { class: "muted" }, ` · ${humanize(entry.entityType)} #${entry.entityId ?? ""}`) : null),
          h("div", { class: "meta small muted" }, `${timeAgo(entry.createdAt)}${entry.details ? ` · ${entry.details}` : ""}`)))));
    },
  },
};

// Builds one widget card and loads it. Unknown names (e.g. from a newer
// server) are skipped instead of showing a broken card.
export function mountWidget(name) {
  const definition = WIDGETS[name];
  if (!definition) return null;
  const body = h("div", { class: "card-body flush" });
  const actionSlot = h("div");
  const card = h("section", { class: `card span-${definition.span}`, "aria-label": definition.title },
    h("div", { class: "card-header" }, h("h2", {}, icon(definition.icon), definition.title), actionSlot), body);

  const context = {
    refresh: async () => {
      body.replaceChildren(loadingState());
      try {
        body.replaceChildren(await definition.render(context));
      } catch (error) {
        body.replaceChildren(errorState(error, context.refresh));
      }
    },
  };
  if (definition.action) actionSlot.append(definition.action(context));
  onDataChanged(context.refresh);  // reload whenever an action anywhere changed data
  context.refresh();
  return card;
}
