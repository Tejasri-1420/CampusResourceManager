// frontend/js/dom.js
// Building blocks for every page.
//
// SECURITY: elements are created with h(), which puts text in with
// textContent - never innerHTML. So a name like "<img onerror=...>" typed
// into a form is shown as plain text and can never run as code (XSS).

import { icon } from "./icons.js";

// h("button", { class: "btn", onClick: save }, "Save") -> <button class="btn">Save</button>
export function h(tag, props = {}, ...children) {
  const element = document.createElement(tag);
  for (const [key, value] of Object.entries(props ?? {})) {
    if (value === undefined || value === null || value === false) continue;
    if (key === "class") element.className = value;
    else if (key === "text") element.textContent = value;
    else if (key === "dataset") Object.assign(element.dataset, value);
    else if (key.startsWith("on") && typeof value === "function") {
      element.addEventListener(key.slice(2).toLowerCase(), value);
    } else if (typeof value !== "string" && key in element) element[key] = value;  // disabled, checked ...
    else element.setAttribute(key, value === true ? "" : String(value));
  }
  appendChildren(element, children);
  return element;
}

function appendChildren(element, children) {
  for (const child of children.flat(Infinity)) {
    if (child === null || child === undefined || child === false) continue;
    element.append(child instanceof Node ? child : document.createTextNode(String(child)));
  }
}

export { icon };

// ------------------------------------------------------------- formatting

const MONTHS = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];
const DAYS = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"];

// "2026-11-20 10:00" (the server's format) -> Date in local time
export function parseServerDate(text) {
  const [date, time = "00:00"] = String(text).split(/[ T]/);
  const [year, month, day] = date.split("-").map(Number);
  const [hour, minute] = time.split(":").map(Number);
  return new Date(year, month - 1, day, hour, minute);
}

const pad = (n) => String(n).padStart(2, "0");
export const formatTime = (date) => `${pad(date.getHours())}:${pad(date.getMinutes())}`;
export const formatDate = (date) => `${DAYS[date.getDay()]} ${date.getDate()} ${MONTHS[date.getMonth()]}`;
export const formatDateTime = (text) => { const d = parseServerDate(text); return `${formatDate(d)}, ${formatTime(d)}`; };

export function formatRange(startText, endText) {
  const start = parseServerDate(startText);
  const end = parseServerDate(endText);
  const sameDay = start.toDateString() === end.toDateString();
  return sameDay ? `${formatDate(start)} · ${formatTime(start)}–${formatTime(end)}`
                 : `${formatDate(start)} ${formatTime(start)} → ${formatDate(end)} ${formatTime(end)}`;
}

export function timeAgo(text) {
  const minutes = Math.round((Date.now() - parseServerDate(text).getTime()) / 60000);
  if (minutes < 1) return "just now";
  if (minutes < 60) return `${minutes} min ago`;
  if (minutes < 24 * 60) return `${Math.round(minutes / 60)} h ago`;
  if (minutes < 7 * 24 * 60) return `${Math.round(minutes / 1440)} d ago`;
  return formatDate(parseServerDate(text));
}

// "UNDER_MAINTENANCE" -> "Under maintenance"
export function humanize(code) {
  const text = String(code ?? "").toLowerCase().replaceAll("_", " ");
  return text.charAt(0).toUpperCase() + text.slice(1);
}

// "YYYY-MM-DD" and "HH:MM" (from <input type=date/time>) -> "YYYY-MM-DD HH:MM"
export const joinDateTime = (date, time) => `${date} ${time}`;
export function isoDate(date) { return `${date.getFullYear()}-${pad(date.getMonth() + 1)}-${pad(date.getDate())}`; }

export function initials(name) {
  return String(name).split(/\s+/).filter((w) => /[a-z]/i.test(w[0] ?? "")).slice(0, 2)
    .map((w) => w[0].toUpperCase()).join("") || "?";
}

// ------------------------------------------------------------------ badges

const TONES = {
  AVAILABLE: "success", BOOKED: "accent", UNDER_MAINTENANCE: "warning", DAMAGED: "danger", RETIRED: "",
  PENDING: "warning", APPROVED: "success", REJECTED: "danger", CANCELLED: "", COMPLETED: "info",
  OPEN: "danger", ASSIGNED: "info", IN_PROGRESS: "accent", RESOLVED: "success", UNREPAIRABLE: "",
  CRITICAL: "danger", HIGH: "warning", MEDIUM: "info", LOW: "",
  ADMIN: "accent", FACULTY: "info", TECHNICIAN: "warning", STUDENT: "success",
};

export function badge(code, label = humanize(code)) {
  return h("span", { class: `badge ${TONES[code] ?? ""}`.trim() }, label);
}

// ------------------------------------------------------------------ states

export const loadingState = (text = "Loading…") =>
  h("div", { class: "state", role: "status" }, h("div", { class: "spinner" }), h("span", {}, text));

export function emptyState(iconName, title, text, action = null) {
  return h("div", { class: "state" }, icon(iconName, "xl"), h("strong", {}, title),
           text ? h("span", { class: "small" }, text) : null, action);
}

export function errorState(error, onRetry) {
  return h("div", { class: "state error", role: "alert" }, icon("alert", "xl"),
           h("strong", {}, "Couldn't load this"), h("span", { class: "small" }, error.message),
           onRetry ? h("button", { class: "btn sm", onClick: onRetry }, icon("refresh"), "Try again") : null);
}

export function formError(message) {
  return h("div", { class: "form-error", role: "alert" }, icon("alert"), h("span", {}, message));
}

// ------------------------------------------------------------- app events
// After any change (booking made, ticket closed ...) every part of the page
// that shows related data reloads: widgets, lists and the unread counter.
const DATA_CHANGED = "labops:data-changed";
export const emitDataChanged = () => document.dispatchEvent(new CustomEvent(DATA_CHANGED));
export const onDataChanged = (listener) => document.addEventListener(DATA_CHANGED, listener);

// ------------------------------------------------------------------ toasts

export function toast(message, tone = "success") {
  let container = document.querySelector(".toasts");
  if (!container) {
    container = h("div", { class: "toasts", "aria-live": "polite" });
    document.body.append(container);
  }
  const item = h("div", { class: `toast ${tone}` }, icon(tone === "error" ? "alert" : "check"), h("span", {}, message));
  container.append(item);
  setTimeout(() => item.remove(), 4000);
}

// ----------------------------------------------------------------- dialogs

// Opens a modal <dialog> containing `body` (a form). When the user confirms,
// `onConfirm()` runs; if it throws, its message is shown inside the dialog
// and the dialog stays open. Resolves with onConfirm's result, or null if cancelled.
export function openDialog({ title, description, body, confirmLabel = "Save", tone = "primary", onConfirm }) {
  return new Promise((resolve) => {
    const errorSlot = h("div");
    const confirmButton = h("button", { class: `btn ${tone}`, type: "submit" }, confirmLabel);
    const form = h("form", { class: "form", method: "dialog" },
      h("div", { class: "dialog-header" }, h("h2", {}, title),
        description ? h("p", { class: "muted small" }, description) : null),
      h("div", { class: "dialog-body form" }, errorSlot, body),
      h("div", { class: "dialog-footer btn-row" },
        h("button", { class: "btn ghost", type: "button", onClick: () => close(null) }, "Cancel"), confirmButton));
    const dialog = h("dialog", { class: "dialog" }, form);

    let settled = false;
    function close(value) {
      if (settled) return;
      settled = true;
      dialog.close();
      dialog.remove();
      resolve(value);
    }

    form.addEventListener("submit", async (event) => {
      event.preventDefault();
      errorSlot.replaceChildren();
      confirmButton.disabled = true;
      try {
        close(await onConfirm(new FormData(form)));
      } catch (error) {
        errorSlot.replaceChildren(formError(error.message));
        confirmButton.disabled = false;
      }
    });
    dialog.addEventListener("cancel", () => close(null));  // Esc key
    document.body.append(dialog);
    dialog.showModal();
    form.querySelector("input, select, textarea")?.focus();
  });
}

export function confirmAction(title, description, confirmLabel = "Confirm", tone = "primary") {
  return openDialog({ title, description, body: null, confirmLabel, tone, onConfirm: async () => true })
    .then((result) => result === true);
}

// ------------------------------------------------------- tables & tabs

// dataTable([{ label, render: (row) => node|text, class? }], rows, emptyNode)
export function dataTable(columns, rows, empty) {
  if (!rows.length) return empty;
  return h("div", { class: "table-wrap" },
    h("table", { class: "table" },
      h("thead", {}, h("tr", {}, columns.map((c) => h("th", { class: c.class ?? "", scope: "col" }, c.label)))),
      h("tbody", {}, rows.map((row) => h("tr", {}, columns.map((c) => h("td", { class: c.class ?? "" }, c.render(row))))))));
}

// tabs([{ id, label, count? }], activeId, onSelect) -> element with .setActive(id)
export function tabs(items, activeId, onSelect) {
  const buttons = new Map();
  const bar = h("div", { class: "tabs", role: "tablist" }, items.map((item) => {
    const button = h("button", { class: "tab", type: "button", role: "tab", onClick: () => { bar.setActive(item.id); onSelect(item.id); } },
      item.label, item.count !== undefined ? h("span", { class: "count-pill" }, String(item.count)) : null);
    buttons.set(item.id, button);
    return button;
  }));
  bar.setActive = (id) => {
    for (const [key, button] of buttons) {
      button.classList.toggle("active", key === id);
      button.setAttribute("aria-selected", String(key === id));
    }
  };
  bar.setActive(activeId);
  return bar;
}

// Waits until the user stops typing before running `fn` (fewer requests).
export function debounce(fn, milliseconds = 300) {
  let timer;
  return (...args) => { clearTimeout(timer); timer = setTimeout(() => fn(...args), milliseconds); };
}

// Shown when a page needs a permission this user doesn't have. (The server
// would refuse the requests anyway; this just explains it nicely.)
export function noAccess(what) {
  return h("section", { class: "card" }, emptyState("shield", "You don't have access to this page",
    `Your role can't ${what}. Ask an administrator if you think this is wrong.`));
}

// A labelled form field: field("Email", h("input", {...}), "hint text")
export function field(label, control, hint) {
  const id = control.id || `f-${Math.random().toString(36).slice(2, 9)}`;
  control.id = id;
  return h("div", { class: "field" }, h("label", { for: id }, label), control,
           hint ? h("span", { class: "hint" }, hint) : null);
}
