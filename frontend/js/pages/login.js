// frontend/js/pages/login.js
import { api, safeNextPage } from "../api.js";
import { h, field, formError } from "../dom.js";
import { authLayout } from "./auth-layout.js";

const next = safeNextPage(new URLSearchParams(location.search).get("next"));

// Already logged in? Go straight on (and don't loop back here on 401).
api.get("/api/auth/me", { redirectOn401: false }).then(() => location.replace(next), () => render());

function render() {
  const email = h("input", { class: "input", type: "email", name: "email", autocomplete: "username", required: true,
                             placeholder: "you@campus.edu", maxlength: 254 });
  const password = h("input", { class: "input", type: "password", name: "password", autocomplete: "current-password",
                                required: true, maxlength: 128 });
  const errorSlot = h("div");
  const submit = h("button", { class: "btn primary block", type: "submit" }, "Sign in");

  const form = h("form", { class: "form", novalidate: false }, errorSlot,
    field("Email", email), field("Password", password), submit);

  form.addEventListener("submit", async (event) => {
    event.preventDefault();
    errorSlot.replaceChildren();
    submit.disabled = true;
    submit.textContent = "Signing in…";
    try {
      await api.post("/api/auth/login", { email: email.value, password: password.value }, { redirectOn401: false });
      location.replace(next);
    } catch (error) {
      errorSlot.replaceChildren(formError(error.message));
      password.value = "";
      password.focus();
      submit.disabled = false;
      submit.textContent = "Sign in";
    }
  });

  // Demo accounts (from database/seed.sql). Clicking fills in the email only;
  // the password is whatever was set with CRM_DEMO_PASSWORD on the server.
  const demo = [["Admin", "admin@campus.edu"], ["Faculty", "meena.iyer@campus.edu"],
                ["Technician", "suresh.babu@campus.edu"], ["Student", "asha.raman@campus.edu"]];
  const demoBox = h("div", { class: "demo-box" },
    h("strong", {}, "Demo accounts"),
    h("div", {}, "Pick one to fill in the email. Use the password set with CRM_DEMO_PASSWORD."),
    h("div", { class: "demo-accounts" }, demo.map(([role, address]) =>
      h("button", { class: "btn sm", type: "button", onClick: () => { email.value = address; password.focus(); } }, role))));

  authLayout([
    h("h1", {}, "Welcome back"),
    h("p", { class: "sub" }, "Sign in to book equipment, manage labs and track repairs."),
    form,
    h("p", { class: "auth-footer" }, "New student? ", h("a", { href: "/pages/register.html" }, "Create an account")),
    demoBox,
  ]);
  email.focus();
}
