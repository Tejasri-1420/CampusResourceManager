// frontend/js/pages/register.js
// Student self-registration. Staff accounts are created by an administrator.
// All real validation happens on the server; the checks here only give
// faster feedback.
import { api } from "../api.js";
import { h, field, formError } from "../dom.js";
import { authLayout } from "./auth-layout.js";

const input = (name, props = {}) => h("input", { class: "input", name, ...props });

const fullName = input("fullName", { required: true, maxlength: 100, autocomplete: "name" });
const email = input("email", { type: "email", required: true, maxlength: 254, autocomplete: "email" });
const rollNumber = input("rollNumber", { required: true, maxlength: 30, placeholder: "e.g. 23IT050" });
const department = input("department", { maxlength: 100, placeholder: "e.g. IT" });
const year = h("select", { class: "input", name: "yearOfStudy" },
  [1, 2, 3, 4, 5].map((y) => h("option", { value: String(y) }, `Year ${y}`)));
const password = input("password", { type: "password", required: true, minlength: 8, maxlength: 128, autocomplete: "new-password" });
const confirm = input("confirm", { type: "password", required: true, autocomplete: "new-password" });
const errorSlot = h("div");
const submit = h("button", { class: "btn primary block", type: "submit" }, "Create account");

const form = h("form", { class: "form" }, errorSlot,
  field("Full name", fullName),
  field("College email", email),
  h("div", { class: "form-row" }, field("Roll number", rollNumber), field("Year of study", year)),
  field("Department", department),
  h("div", { class: "form-row" },
    field("Password", password, "At least 8 characters, with a letter and a digit"),
    field("Confirm password", confirm)),
  submit);

form.addEventListener("submit", async (event) => {
  event.preventDefault();
  errorSlot.replaceChildren();
  if (password.value !== confirm.value) {
    errorSlot.replaceChildren(formError("The two passwords don't match"));
    confirm.focus();
    return;
  }
  submit.disabled = true;
  try {
    await api.post("/api/auth/register", {
      fullName: fullName.value, email: email.value, rollNumber: rollNumber.value,
      department: department.value, yearOfStudy: Number(year.value), password: password.value,
    }, { redirectOn401: false });
    location.replace("/pages/dashboard.html");  // the server already logged us in
  } catch (error) {
    errorSlot.replaceChildren(formError(error.message));
    submit.disabled = false;
  }
});

authLayout([
  h("h1", {}, "Create your account"),
  h("p", { class: "sub" }, "Students can sign up here. Faculty and technician accounts are created by the administrator."),
  form,
  h("p", { class: "auth-footer" }, "Already registered? ", h("a", { href: "/pages/login.html" }, "Sign in")),
]);
fullName.focus();
