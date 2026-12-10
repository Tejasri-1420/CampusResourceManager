// frontend/js/pages/analytics.js
// Module 7 (analytics & reports). Every number on this page is calculated by
// the C++ ReportService; the page only draws it:
//   GET /api/reports/usage?from=&to=         labs, equipment, bookings per day
//   GET /api/reports/maintenance?from=&to=   tickets, resolution times, technicians
//   GET /api/reports/inventory               items and category totals
// Downloads use /api/reports/{kind}/export?format=csv|txt (CsvReportWriter /
// TextReportWriter in C++; a copy is archived on the server).
import { api } from "../api.js";
import { initPage, pageHeader } from "../layout.js";
import { h, icon, badge, humanize, dataTable, emptyState, loadingState, errorState, isoDate, noAccess,
         field } from "../dom.js";
import { barChart, doughnutChart, lineChart } from "../charts.js";

const page = await initPage({ title: "Analytics & reports", active: "analytics" });
const canExport = page.can("EXPORT_REPORTS");

if (!page.can("VIEW_ANALYTICS")) {
  page.content.append(noAccess("view analytics"));
} else {
  render();
}

function daysAgo(days) { const d = new Date(); d.setDate(d.getDate() - days); return d; }

function card(title, iconName, span, body, action = null) {
  return h("section", { class: `card span-${span}` },
    h("div", { class: "card-header" }, h("h2", {}, icon(iconName), title), action), body);
}

function stat(iconName, tone, value, label) {
  return h("div", { class: "stat" }, h("div", { class: `stat-icon ${tone}` }, icon(iconName)),
    h("div", {}, h("div", { class: "stat-value" }, String(value)), h("div", { class: "stat-label" }, label)));
}

// <a> links that download a report for the chosen period (CSV and text).
function exportLinks(kind, period, label) {
  if (!canExport) return null;
  const query = (format) => `/api/reports/${kind}/export?format=${format}&from=${period.from}&to=${period.to}`;
  return h("div", { class: "btn-row" },
    h("a", { class: "btn sm", href: query("csv"), download: "", title: `${label} as CSV (Excel)` }, icon("arrowRight"), "CSV"),
    h("a", { class: "btn sm ghost", href: query("txt"), download: "", title: `${label} as a printable text report` }, "TXT"));
}

function render() {
  const from = h("input", { class: "input", type: "date", value: isoDate(daysAgo(29)), "aria-label": "From" });
  const to = h("input", { class: "input", type: "date", value: isoDate(new Date()), "aria-label": "To" });
  const presets = h("div", { class: "btn-row" }, [[7, "7 days"], [30, "30 days"], [90, "90 days"]].map(([days, label]) =>
    h("button", { class: "btn sm ghost", type: "button", onClick: () => {
      from.value = isoDate(daysAgo(days - 1));
      to.value = isoDate(new Date());
      load();
    } }, label)));
  const body = h("div", {}, loadingState("Calculating…"));

  page.content.append(
    pageHeader("Analytics & reports", "Utilization, demand and maintenance performance, calculated by the C++ server."),
    h("section", { class: "card" }, h("div", { class: "toolbar" },
      field("From", from), field("To", to),
      h("button", { class: "btn primary", type: "button", onClick: () => load() }, icon("refresh"), "Update"),
      h("div", { class: "spacer" }), presets)),
    h("div", { class: "grid" }, body));

  async function load() {
    body.replaceChildren(loadingState("Calculating…"));
    const period = { from: from.value, to: to.value };
    try {
      const query = `from=${period.from}&to=${period.to}`;
      const [usage, maintenance, inventory] = await Promise.all([
        api.get(`/api/reports/usage?${query}`),
        api.get(`/api/reports/maintenance?${query}`),
        api.get("/api/reports/inventory"),
      ]);
      const { layout, drawCharts } = build(usage, maintenance, inventory, period);
      body.replaceChildren(layout);  // on the page first, so Chart.js can measure the boxes
      await drawCharts();
    } catch (error) {
      body.replaceChildren(errorState(error, load));
    }
  }
  load();
}

function build(usage, maintenance, inventory, period) {
  const totalRequests = usage.bookingsPerDay.reduce((sum, day) => sum + day.count, 0);
  const labHours = usage.labs.reduce((sum, lab) => sum + lab.bookedMinutes, 0) / 60;
  const unitHours = usage.equipment.reduce((sum, item) => sum + item.unitHours, 0);

  const perDay = h("div", { class: "chart-box" });
  const outcomes = h("div", { class: "chart-box" });
  const labsChart = h("div", { class: "chart-box" });
  const priorities = h("div", { class: "chart-box" });

  const statuses = ["APPROVED", "COMPLETED", "PENDING", "REJECTED", "CANCELLED"];
  const outcomeValues = statuses.map((s) => usage.bookingsByStatus[s] ?? 0);
  const priorityOrder = ["CRITICAL", "HIGH", "MEDIUM", "LOW"];
  const priorityValues = priorityOrder.map((p) => maintenance.byPriority[p] ?? 0);

  const layout = h("div", { class: "grid dashboard-grid" },
    h("section", { class: "card span-12" }, h("div", { class: "card-body" }, h("div", { class: "stats" },
      stat("calendar", "", totalRequests, "Booking requests in period"),
      stat("flask", "info", labHours.toFixed(1), "Lab hours booked"),
      stat("box", "success", unitHours.toFixed(1), "Equipment unit-hours"),
      stat("wrench", "warning", maintenance.reported, "Problems reported"),
      stat("clock", "danger", maintenance.closed ? `${maintenance.averageResolutionHours.toFixed(1)} h` : "–", "Average time to fix")))),

    card("Booking requests per day", "activity", 8, h("div", { class: "card-body" }, perDay), exportLinks("usage", period, "Usage report")),
    card("Request outcomes", "check", 4, h("div", { class: "card-body" },
      outcomeValues.some((v) => v > 0) ? outcomes : emptyState("calendar", "No bookings in this period", ""))),

    card("Lab utilization", "flask", 6, h("div", { class: "card-body" }, labsChart)),
    card("Most used equipment", "box", 6, h("div", { class: "card-body flush" }, dataTable([
      { label: "Item", render: (i) => [h("div", { class: "cell-title" }, i.name), h("div", { class: "cell-sub" }, i.category)] },
      { label: "Bookings", render: (i) => String(i.bookings) },
      { label: "Unit-hours", render: (i) => i.unitHours.toFixed(1) },
    ], usage.equipment.filter((i) => i.bookings > 0).slice(0, 8), emptyState("box", "No equipment was booked", "")))),

    card("Problems by priority", "alert", 4, h("div", { class: "card-body" },
      priorityValues.some((v) => v > 0) ? priorities : emptyState("check", "No problems reported", "")),
      exportLinks("maintenance", period, "Maintenance report")),
    card("Technicians", "users", 4, h("div", { class: "card-body flush" }, dataTable([
      { label: "Technician", render: (t) => t.name },
      { label: "Closed", render: (t) => String(t.closedInPeriod) },
      { label: "Open now", render: (t) => String(t.openNow) },
    ], maintenance.technicians, emptyState("users", "No technicians", "")))),
    card("Most reported equipment", "wrench", 4, h("div", { class: "card-body flush" }, dataTable([
      { label: "Item", render: (e) => e.name },
      { label: "Tickets", render: (e) => String(e.tickets) },
    ], maintenance.mostReportedEquipment, emptyState("check", "Nothing reported", "")))),

    card("Inventory by category", "layers", 12, h("div", { class: "card-body flush" }, dataTable([
      { label: "Category", render: (c) => h("span", { class: "cell-title" }, c.category) },
      { label: "Item types", render: (c) => String(c.items) },
      { label: "Units", render: (c) => String(c.units) },
      { label: "Free now", render: (c) => String(c.availableNow) },
      { label: "Out of service", render: (c) => c.outOfService ? badge("DAMAGED", `${c.outOfService} item(s)`) : h("span", { class: "faint" }, "–") },
    ], inventory.categories, emptyState("box", "No equipment yet", ""))),
      exportLinks("inventory", period, "Inventory report")),

    page.can("VIEW_AUDIT_LOG") && canExport ? card("Audit log export", "shield", 12, h("div", { class: "card-body" },
      h("p", { class: "muted" }, `Every recorded action between ${period.from} and ${period.to}. `,
        h("a", { href: "/pages/audit.html" }, "Open the audit log"), " to browse it on screen.")),
      exportLinks("audit", period, "Audit log")) : null);

  // Charts are drawn once the layout is on the page (Chart.js loads on first use).
  const drawCharts = () => Promise.all([
    lineChart(perDay, usage.bookingsPerDay.map((d) => d.date.slice(5)), usage.bookingsPerDay.map((d) => d.count), { label: "Requests" }),
    outcomeValues.some((v) => v > 0)
      ? doughnutChart(outcomes, statuses.map(humanize), outcomeValues, ["--success", "--info", "--warning", "--danger", "--text-faint"])
      : null,
    barChart(labsChart, usage.labs.map((l) => l.code), usage.labs.map((l) => Number(l.percent.toFixed(1))), { suffix: "%", max: 100 }),
    priorityValues.some((v) => v > 0) ? doughnutChart(priorities, priorityOrder.map(humanize), priorityValues) : null,
  ]);
  return { layout, drawCharts };
}
