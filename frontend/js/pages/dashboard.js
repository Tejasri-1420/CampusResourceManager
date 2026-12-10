// frontend/js/pages/dashboard.js
// One dashboard page for all four roles. Which widgets appear is decided by
// the server: GET /api/auth/me returns user->dashboardWidgets(), a C++
// VIRTUAL function, so a Student and an Admin get different dashboards
// from exactly the same code (runtime polymorphism, visible in the UI).
import { initPage } from "../layout.js";
import { h, badge, formatDate } from "../dom.js";
import { mountWidget } from "../widgets.js";

const page = await initPage({ title: "Dashboard", active: "dashboard" });
const { user } = page;

const hour = new Date().getHours();
const greeting = hour < 12 ? "Good morning" : hour < 17 ? "Good afternoon" : "Good evening";
const intro = {
  STUDENT: "Book equipment, track your requests and report anything broken.",
  FACULTY: "Review student requests and reserve labs for your classes.",
  TECHNICIAN: "Work through the maintenance queue, most urgent first.",
  ADMIN: "Everything at a glance: inventory, bookings, repairs and activity.",
}[user.role];

page.content.append(
  h("section", { class: "welcome" },
    h("div", {},
      h("h1", {}, `${greeting}, ${user.fullName.split(" ")[0] === "Dr." ? user.fullName : user.fullName.split(" ")[0]}`),
      h("p", { class: "muted" }, intro)),
    h("div", { class: "btn-row" }, badge(user.role), h("span", { class: "badge plain" }, formatDate(new Date())))),
  h("div", { class: "grid dashboard-grid" },
    page.profile.dashboardWidgets.map(mountWidget).filter(Boolean)));
