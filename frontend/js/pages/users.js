// frontend/js/pages/users.js
// Module 1, administration: list, create, activate and deactivate accounts.
// Only roles with MANAGE_USERS see this page - and the server refuses
// every /api/users request from anyone else (403).
import { api } from "../api.js";
import { initPage, pageHeader } from "../layout.js";
import { h, icon, badge, dataTable, emptyState, loadingState, errorState, toast, confirmAction, tabs, initials,
         noAccess, emitDataChanged, onDataChanged } from "../dom.js";
import { createUserDialog } from "../dialogs.js";

const page = await initPage({ title: "Users", active: "users" });

if (!page.can("MANAGE_USERS")) {
  page.content.append(noAccess("manage user accounts"));
} else {
  render();
}

function render() {
  let role = "";
  const search = h("input", { class: "input", type: "search", placeholder: "Search name or email…", "aria-label": "Search users" });
  const results = h("div", { class: "card-body flush" });
  const tabBar = tabs([{ id: "", label: "Everyone" }, { id: "STUDENT", label: "Students" }, { id: "FACULTY", label: "Faculty" },
                       { id: "TECHNICIAN", label: "Technicians" }, { id: "ADMIN", label: "Admins" }],
                      "", (id) => { role = id; load(); });

  page.content.append(
    pageHeader("Users", "Accounts for students, faculty, technicians and administrators.",
      h("button", { class: "btn primary", onClick: async () => {
        const user = await createUserDialog();
        if (user) { toast(`Account created for ${user.fullName}`); emitDataChanged(); }
      } }, icon("plus"), "Add user")),
    h("section", { class: "card" },
      h("div", { class: "toolbar" }, tabBar, h("div", { class: "search" }, icon("search"), search)),
      results));

  let users = [];
  async function load() {
    results.replaceChildren(loadingState());
    try {
      ({ users } = await api.get(`/api/users${role ? `?role=${role}` : ""}`));
      show();
    } catch (error) {
      results.replaceChildren(errorState(error, load));
    }
  }

  function show() {
    const needle = search.value.trim().toLowerCase();
    const visible = users.filter((u) => `${u.fullName} ${u.email}`.toLowerCase().includes(needle));
    results.replaceChildren(dataTable([
      { label: "Name", render: (u) => h("div", { class: "user-chip" }, h("div", { class: "avatar" }, initials(u.fullName)),
          h("div", {}, h("div", { class: "cell-title" }, u.fullName), h("div", { class: "cell-sub" }, u.email))) },
      { label: "Role", render: (u) => badge(u.role) },
      { label: "Department", render: (u) => u.department || h("span", { class: "faint" }, "–") },
      { label: "Details", render: (u) => ({
          STUDENT: `${u.rollNumber} · Year ${u.yearOfStudy}`, FACULTY: u.designation, TECHNICIAN: u.specialization, ADMIN: "",
        }[u.role] || h("span", { class: "faint" }, "–")) },
      { label: "Status", render: (u) => badge(u.active ? "APPROVED" : "CANCELLED", u.active ? "Active" : "Deactivated") },
      { label: "", class: "cell-actions", render: (u) => u.id === page.user.id ? h("span", { class: "faint small" }, "You")
          : h("button", { class: `btn sm ${u.active ? "danger" : "success"}`, onClick: async () => {
              if (u.active && !await confirmAction(`Deactivate ${u.fullName}?`,
                "They are signed out immediately and can't sign in until reactivated. Their history is kept.", "Deactivate", "danger")) return;
              try {
                await api.put(`/api/users/${u.id}/status`, { active: !u.active });
                toast(u.active ? "Account deactivated" : "Account reactivated");
                emitDataChanged();
              } catch (error) { toast(error.message, "error"); }
            } }, u.active ? "Deactivate" : "Reactivate") },
    ], visible, emptyState("users", "No matching users", "")));
  }

  search.addEventListener("input", show);
  onDataChanged(load);
  load();
}
