// frontend/js/layout.js
// Builds the shared app shell (sidebar + top bar) for every logged-in page.
//
//   const page = await initPage({ title: "Dashboard", active: "dashboard" });
//   page.content.append(...)        // the page's own content
//   page.profile                    // GET /api/auth/me (user, permissions, widgets)
//   page.can("APPROVE_BOOKINGS")    // hide/show actions (the SERVER still checks!)
//
// Navigation items are shown according to the user's permissions. Hiding a
// link is only for convenience; every API call is authorized on the server.

import { api } from "./api.js";
import { h, icon, initials, badge, toast, onDataChanged } from "./dom.js";

// `requires`: the item is only shown to roles with that permission.
const NAV = [
  { section: "Overview" },
  { id: "dashboard", href: "/pages/dashboard.html", label: "Dashboard", icon: "dashboard" },
  { id: "notifications", href: "/pages/notifications.html", label: "Notifications", icon: "bell", counter: true },
  { section: "Resources" },
  { id: "equipment", href: "/pages/equipment.html", label: "Equipment", icon: "box", requires: "VIEW_EQUIPMENT" },
  { id: "labs", href: "/pages/labs.html", label: "Laboratories", icon: "flask", requires: "VIEW_LABS" },
  { id: "bookings", href: "/pages/bookings.html", label: "Bookings", icon: "calendar" },
  { id: "maintenance", href: "/pages/maintenance.html", label: "Maintenance", icon: "wrench" },
  { section: "Administration", requires: "MANAGE_USERS" },
  { id: "users", href: "/pages/users.html", label: "Users", icon: "users", requires: "MANAGE_USERS" },
  { id: "analytics", href: "/pages/analytics.html", label: "Analytics & reports", icon: "chart", requires: "VIEW_ANALYTICS" },
  { id: "audit", href: "/pages/audit.html", label: "Audit log", icon: "shield", requires: "VIEW_AUDIT_LOG" },
  { section: "Account" },
  { id: "profile", href: "/pages/profile.html", label: "Profile & security", icon: "user" },
];

export async function initPage({ title, active }) {
  const profile = await api.get("/api/auth/me");  // 401 -> login page
  const permissions = new Set(profile.permissions);
  const can = (permission) => permissions.has(permission);

  const unreadCounters = [];
  const navItems = [];
  for (const item of NAV) {
    if (item.requires && !can(item.requires)) continue;
    if (item.section) { navItems.push(h("div", { class: "nav-section" }, item.section)); continue; }
    const counter = item.counter ? h("span", { class: "dot-count count hidden" }) : null;
    if (counter) unreadCounters.push(counter);
    navItems.push(h("a", { href: item.href, class: item.id === active ? "active" : "",
                           "aria-current": item.id === active ? "page" : null },
                    icon(item.icon), h("span", {}, item.label), counter));
  }

  const user = profile.user;
  const shell = h("div", { class: "shell" });
  const bellCount = h("span", { class: "dot-count hidden" });
  unreadCounters.push(bellCount);
  const content = h("main", { class: "content", id: "content" });

  const sidebar = h("aside", { class: "sidebar", "aria-label": "Main navigation" },
    h("div", { class: "brand" }, h("div", { class: "brand-mark" }, icon("layers")),
      h("div", {}, h("div", { class: "brand-name" }, "LabOps"), h("div", { class: "brand-sub" }, "Campus Resource Manager"))),
    h("nav", { class: "nav" }, navItems),
    h("div", { class: "sidebar-footer" },
      h("div", { class: "user-chip" }, h("div", { class: "avatar" }, initials(user.fullName)),
        h("div", { class: "who" }, h("div", {}, user.fullName), h("div", { class: "small muted" }, user.email)),
        h("button", { class: "icon-button", title: "Log out", "aria-label": "Log out", onClick: logout }, icon("logout")))));

  const topbar = h("header", { class: "topbar" },
    h("button", { class: "icon-button menu-toggle", "aria-label": "Open menu",
                  onClick: () => shell.classList.toggle("nav-open") }, icon("menu")),
    h("div", { class: "title" }, h("h1", {}, title)),
    badge(user.role),
    h("a", { class: "icon-button", href: "/pages/notifications.html", title: "Notifications",
             "aria-label": "Notifications" }, icon("bell"), bellCount));

  shell.append(sidebar, h("div", { class: "scrim", onClick: () => shell.classList.remove("nav-open") }),
               h("div", { class: "main" }, topbar, content));
  document.body.replaceChildren(shell);
  document.title = `${title} · LabOps`;

  async function refreshUnread() {
    try {
      const { unreadCount } = await api.get("/api/notifications?unread=1");
      for (const counter of unreadCounters) {
        counter.textContent = unreadCount > 9 ? "9+" : String(unreadCount);
        counter.classList.toggle("hidden", unreadCount === 0);
      }
    } catch { /* the badge is not essential */ }
  }
  refreshUnread();
  onDataChanged(refreshUnread);  // actions often create notifications

  return { profile, user, can, content, refreshUnread };
}

async function logout() {
  try {
    await api.post("/api/auth/logout");
  } catch (error) {
    toast(error.message, "error");
  }
  location.href = "/pages/login.html";
}

// Standard page heading inside the content area.
export function pageHeader(title, description, ...actions) {
  return h("div", { class: "page-header" },
    h("div", {}, h("h1", {}, title), description ? h("p", { class: "muted" }, description) : null),
    actions.length ? h("div", { class: "btn-row" }, actions) : null);
}
