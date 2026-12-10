// frontend/js/pages/auth-layout.js
// The two-column layout shared by the login and registration pages.
import { h, icon } from "../dom.js";

export function authLayout(card) {
  const feature = (iconName, text) => h("li", {}, icon(iconName), text);
  document.body.replaceChildren(
    h("div", { class: "auth" },
      h("aside", { class: "auth-aside" },
        h("div", { class: "brand-row" },
          h("div", { class: "user-chip" }, h("div", { class: "brand-mark" }, icon("layers")),
            h("div", {}, h("div", { class: "brand-name" }, "LabOps"),
              h("div", { class: "brand-sub" }, "Campus Resource Manager")))),
        h("div", {},
          h("h2", {}, "Labs, equipment and repairs in one place."),
          h("ul", {},
            feature("calendar", "Book equipment and labs without double bookings"),
            feature("check", "Faculty approve student requests in one click"),
            feature("wrench", "Technicians see the most urgent repairs first"),
            feature("chart", "Administrators track utilization and history"))),
        h("p", { class: "faint small" }, "IT23304 Object Oriented Programming · C++17 project")),
      h("main", { class: "auth-main" }, h("div", { class: "auth-card" }, card))));
}
