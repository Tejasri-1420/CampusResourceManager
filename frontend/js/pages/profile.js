// frontend/js/pages/profile.js
// The user's own details, what their role allows, and password change.
import { api } from "../api.js";
import { initPage, pageHeader } from "../layout.js";
import { h, icon, badge, humanize, field, formError, initials } from "../dom.js";

const page = await initPage({ title: "Profile & security", active: "profile" });
const { user, profile } = page;

// ---- details: the role-specific rows come from the derived C++ class
// (rollNumber for Student, designation for Faculty, ...)
const rows = [["Email", user.email], ["Role", badge(user.role)], ["Department", user.department || "–"]];
if (user.role === "STUDENT") rows.push(["Roll number", user.rollNumber], ["Year of study", `Year ${user.yearOfStudy}`]);
if (user.role === "FACULTY") rows.push(["Designation", user.designation || "–"]);
if (user.role === "TECHNICIAN") rows.push(["Specialization", user.specialization || "–"]);
rows.push(["Booking limit", profile.maxActiveBookings ? `${profile.maxActiveBookings} active bookings` : "Not applicable"]);

const details = h("section", { class: "card span-6" },
  h("div", { class: "card-header" }, h("h2", {}, icon("user"), "Your details")),
  h("div", { class: "card-body" },
    h("div", { class: "user-chip" }, h("div", { class: "avatar" }, initials(user.fullName)),
      h("div", {}, h("h2", {}, user.fullName), h("div", { class: "muted small" }, `Account #${user.id}`)))),
  h("ul", { class: "list" }, rows.map(([label, value]) =>
    h("li", { class: "list-item" }, h("span", { class: "grow muted" }, label), h("span", {}, value)))));

const permissions = h("section", { class: "card span-6" },
  h("div", { class: "card-header" }, h("h2", {}, icon("shield"), "What your role can do")),
  h("div", { class: "card-body" },
    h("p", { class: "muted small" }, "These permissions come from your role and are checked by the server on every request."),
    h("div", { class: "demo-accounts" }, profile.permissions.map((p) => h("span", { class: "badge accent plain" }, humanize(p))))));

// ---- password change
const input = (name, autocomplete) => h("input", { class: "input", type: "password", name, autocomplete, required: true, maxlength: 128 });
const current = input("current", "current-password");
const next = input("next", "new-password");
const confirm = input("confirm", "new-password");
const errorSlot = h("div");
const submit = h("button", { class: "btn primary", type: "submit" }, icon("key"), "Change password");
const form = h("form", { class: "form" }, errorSlot,
  field("Current password", current),
  h("div", { class: "form-row" }, field("New password", next, "8+ characters with a letter and a digit"), field("Repeat new password", confirm)),
  h("p", { class: "muted small" }, "For safety you will be signed out on every device and asked to sign in again."),
  h("div", { class: "btn-row" }, submit));

form.addEventListener("submit", async (event) => {
  event.preventDefault();
  errorSlot.replaceChildren();
  if (next.value !== confirm.value) { errorSlot.replaceChildren(formError("The new passwords don't match")); return; }
  submit.disabled = true;
  try {
    await api.put("/api/auth/password", { currentPassword: current.value, newPassword: next.value });
    location.href = "/pages/login.html";
  } catch (error) {
    errorSlot.replaceChildren(formError(error.message));
    submit.disabled = false;
  }
});

page.content.append(
  pageHeader("Profile & security", "Your account details and password."),
  h("div", { class: "grid dashboard-grid" }, details, permissions,
    h("section", { class: "card span-12" },
      h("div", { class: "card-header" }, h("h2", {}, icon("key"), "Change password")),
      h("div", { class: "card-body" }, form))));
