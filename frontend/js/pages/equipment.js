// frontend/js/pages/equipment.js
// Module 2 (inventory). Searching uses the server's overloaded search:
//   text only          -> GET /api/equipment?q=...            search(user, text)
//   text + category    -> GET /api/equipment?q=...&category=  search(user, text, category)
//   lab                -> GET /api/equipment?labId=...        listByLab(user, labId)
// Buttons appear according to permissions; the server re-checks every action.
import { api } from "../api.js";
import { initPage, pageHeader } from "../layout.js";
import { h, icon, badge, dataTable, emptyState, loadingState, errorState, toast, confirmAction, debounce,
         noAccess, emitDataChanged, onDataChanged } from "../dom.js";
import { bookEquipmentDialog, reportProblemDialog, equipmentFormDialog, equipmentStatusDialog } from "../dialogs.js";

const page = await initPage({ title: "Equipment", active: "equipment" });
const canBook = page.can("CREATE_EQUIPMENT_BOOKING");
const canReport = page.can("REPORT_DAMAGE");
const canManage = page.can("MANAGE_EQUIPMENT");

if (!page.can("VIEW_EQUIPMENT")) {
  page.content.append(noAccess("view the equipment inventory"));
} else {
  start();
}

async function start() {
  let labs = [];
  let allItems = [];
  try {
    [{ labs }, { equipment: allItems }] = await Promise.all([api.get("/api/labs"), api.get("/api/equipment")]);
  } catch (error) {
    page.content.append(errorState(error, () => location.reload()));
    return;
  }

  // ---- toolbar
  const search = h("input", { class: "input", type: "search", placeholder: "Search by name or asset tag…", "aria-label": "Search equipment" });
  const categories = [...new Set(allItems.map((item) => item.category))].sort();
  const category = h("select", { class: "input", "aria-label": "Category" },
    h("option", { value: "" }, "All categories"), categories.map((c) => h("option", { value: c }, c)));
  const lab = h("select", { class: "input", "aria-label": "Lab" },
    h("option", { value: "" }, "All labs"), labs.map((l) => h("option", { value: String(l.id) }, l.code)));
  const onlyBookable = h("input", { type: "checkbox" });
  const results = h("div", { class: "card-body flush" });
  const summary = h("span", { class: "muted small" });

  page.content.append(
    pageHeader("Equipment", "Everything you can borrow, where it is and how many are free right now.",
      canReport ? h("button", { class: "btn", onClick: async () => {
        if (await reportProblemDialog(allItems)) { toast("Report sent to the technicians"); emitDataChanged(); }
      } }, icon("wrench"), "Report a problem") : null,
      canManage ? h("button", { class: "btn primary", onClick: async () => {
        const created = await equipmentFormDialog(labs);
        if (created) { toast(`${created.name} added`); emitDataChanged(); }
      } }, icon("plus"), "Add equipment") : null),
    h("section", { class: "card" },
      h("div", { class: "toolbar" },
        h("div", { class: "search" }, icon("search"), search), category, lab,
        h("label", { class: "checkbox small" }, onlyBookable, "Free now"),
        summary),
      results));

  const reload = async () => {
    results.replaceChildren(loadingState());
    const params = new URLSearchParams();
    if (lab.value) params.set("labId", lab.value);
    else {
      if (search.value.trim()) params.set("q", search.value.trim());
      if (category.value) params.set("category", category.value);
    }
    try {
      let { equipment } = await api.get(`/api/equipment?${params}`);
      if (lab.value && search.value.trim()) {  // the lab listing has no text filter: narrow it here
        const needle = search.value.trim().toLowerCase();
        equipment = equipment.filter((i) => `${i.name} ${i.assetTag}`.toLowerCase().includes(needle));
      }
      if (onlyBookable.checked) equipment = equipment.filter((i) => i.bookable && i.availableNow > 0);
      summary.textContent = `${equipment.length} item${equipment.length === 1 ? "" : "s"}`;
      results.replaceChildren(table(equipment, labs));
    } catch (error) {
      results.replaceChildren(errorState(error, reload));
    }
  };

  search.addEventListener("input", debounce(reload));
  for (const control of [category, lab, onlyBookable]) control.addEventListener("change", reload);
  onDataChanged(async () => { ({ equipment: allItems } = await api.get("/api/equipment")); reload(); });
  reload();
}

function availabilityCell(item) {
  const percent = item.quantityTotal ? Math.round((item.availableNow / item.quantityTotal) * 100) : 0;
  const bar = h("span", { class: percent === 0 ? "full" : percent < 34 ? "warn" : "" });
  bar.style.width = `${percent}%`;  // CSSOM (allowed by our Content-Security-Policy)
  return h("div", { class: "availability" }, h("div", { class: "progress" }, bar),
    h("div", { class: "cell-sub" }, `${item.availableNow} of ${item.quantityTotal} free now`));
}

function actions(item, labs) {
  const buttons = [];
  if (canBook && item.bookable) {
    buttons.push(h("button", { class: "btn sm primary", onClick: async () => {
      if (await bookEquipmentDialog(item)) { toast("Request sent"); emitDataChanged(); }
    } }, "Book"));
  }
  if (canReport && item.status !== "RETIRED") {
    buttons.push(h("button", { class: "btn sm ghost", title: "Report a problem", "aria-label": `Report a problem with ${item.name}`,
      onClick: async () => {
        if (await reportProblemDialog([item], item.id)) { toast("Report sent"); emitDataChanged(); }
      } }, icon("wrench")));
  }
  if (canManage) {
    buttons.push(
      h("button", { class: "btn sm", onClick: async () => {
        if (await equipmentFormDialog(labs, item)) { toast("Saved"); emitDataChanged(); }
      } }, "Edit"),
      h("button", { class: "btn sm", onClick: async () => {
        if (await equipmentStatusDialog(item)) { toast("Status changed"); emitDataChanged(); }
      } }, "Status"),
      h("button", { class: "btn sm danger", "aria-label": `Delete ${item.name}`, onClick: async () => {
        if (!await confirmAction(`Delete ${item.name}?`,
          "Only items without any booking or maintenance history can be deleted. Otherwise, retire the item.", "Delete", "danger")) return;
        try { await api.del(`/api/equipment/${item.id}`); toast("Deleted"); emitDataChanged(); }
        catch (error) { toast(error.message, "error"); }
      } }, icon("x")));
  }
  return buttons;
}

function table(items, labs) {
  return dataTable([
    { label: "Item", render: (i) => [h("div", { class: "cell-title" }, i.name), h("div", { class: "cell-sub mono" }, i.assetTag)] },
    { label: "Category", render: (i) => i.category },
    { label: "Location", render: (i) => i.labName || h("span", { class: "muted" }, "Store room") },
    { label: "Availability", render: availabilityCell },
    { label: "Status", render: (i) => [badge(i.effectiveStatus),
        i.conditionNote ? h("div", { class: "cell-sub" }, i.conditionNote) : null] },
    { label: "", class: "cell-actions", render: (i) => actions(i, labs) },
  ], items, emptyState("search", "No equipment found", "Try a different search or filter."));
}
