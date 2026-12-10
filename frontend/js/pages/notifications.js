// frontend/js/pages/notifications.js
import { api } from "../api.js";
import { initPage, pageHeader } from "../layout.js";
import { h, icon, timeAgo, formatDateTime, emptyState, loadingState, errorState, toast } from "../dom.js";

const page = await initPage({ title: "Notifications", active: "notifications" });

const TYPE_ICONS = {
  BOOKING_CREATED: "calendar", BOOKING_APPROVED: "check", BOOKING_REJECTED: "x",
  BOOKING_CANCELLED: "x", MAINTENANCE_UPDATE: "wrench", SYSTEM: "info",
};
const TYPE_TONES = { BOOKING_APPROVED: "success", BOOKING_REJECTED: "danger", BOOKING_CANCELLED: "warning",
                     MAINTENANCE_UPDATE: "warning", BOOKING_CREATED: "", SYSTEM: "info" };

let unreadOnly = false;
const list = h("div", { class: "card-body flush" });
const allTab = h("button", { class: "btn sm", onClick: () => setFilter(false) }, "All");
const unreadTab = h("button", { class: "btn sm ghost", onClick: () => setFilter(true) }, "Unread");
const markAll = h("button", { class: "btn sm", onClick: markAllRead }, icon("check"), "Mark all as read");

page.content.append(
  pageHeader("Notifications", "Updates about your bookings and maintenance tickets.", markAll),
  h("section", { class: "card" },
    h("div", { class: "card-header" }, h("div", { class: "btn-row", role: "tablist" }, allTab, unreadTab)),
    list));

function setFilter(value) {
  unreadOnly = value;
  allTab.className = `btn sm ${value ? "ghost" : ""}`;
  unreadTab.className = `btn sm ${value ? "" : "ghost"}`;
  load();
}

async function markRead(notification) {
  try {
    await api.put(`/api/notifications/${notification.id}/read`);
    page.refreshUnread();
    load();
  } catch (error) { toast(error.message, "error"); }
}

async function markAllRead() {
  try {
    const { message } = await api.put("/api/notifications/read-all");
    toast(message);
    page.refreshUnread();
    load();
  } catch (error) { toast(error.message, "error"); }
}

async function load() {
  list.replaceChildren(loadingState());
  try {
    const { notifications } = await api.get(`/api/notifications${unreadOnly ? "?unread=1" : ""}`);
    if (!notifications.length) {
      list.replaceChildren(emptyState("inbox", unreadOnly ? "No unread notifications" : "No notifications yet",
                                      "You'll be told here when a booking or ticket changes."));
      return;
    }
    list.replaceChildren(h("ul", { class: "list" }, notifications.map((n) =>
      h("li", { class: `list-item ${n.read ? "" : "unread"}` },
        h("div", { class: `stat-icon ${TYPE_TONES[n.type] ?? ""}` }, icon(TYPE_ICONS[n.type] ?? "info")),
        h("div", { class: "grow" }, h("div", {}, n.message),
          h("div", { class: "meta", title: formatDateTime(n.createdAt) }, timeAgo(n.createdAt))),
        n.read ? null : h("button", { class: "btn sm ghost", onClick: () => markRead(n) }, "Mark read")))));
  } catch (error) {
    list.replaceChildren(errorState(error, load));
  }
}

load();
