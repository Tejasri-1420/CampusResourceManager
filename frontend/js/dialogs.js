// frontend/js/dialogs.js
// Forms for the main actions, shared by the dashboard and the management
// pages. Each one sends ONE request; the C++ server checks the rules
// (availability, conflicts, permissions) and its error message is shown
// inside the dialog if something is not allowed.

import { api } from "./api.js";
import { h, field, openDialog, isoDate, joinDateTime } from "./dom.js";

function tomorrow() {
  const date = new Date();
  date.setDate(date.getDate() + 1);
  return isoDate(date);
}

function timeSlotFields(defaults = { start: "10:00", end: "12:00" }) {
  return [
    field("Date", h("input", { class: "input", type: "date", name: "date", required: true, value: tomorrow(), min: isoDate(new Date()) })),
    h("div", { class: "form-row" },
      field("From", h("input", { class: "input", type: "time", name: "start", required: true, value: defaults.start, step: 900 })),
      field("To", h("input", { class: "input", type: "time", name: "end", required: true, value: defaults.end, step: 900 }))),
  ];
}

const purposeField = () =>
  field("Purpose", h("textarea", { class: "input", name: "purpose", maxlength: 500, placeholder: "What is it for? (optional)" }));

// ---------------------------------------------------------------- bookings

export function bookEquipmentDialog(item) {
  return openDialog({
    title: `Book ${item.name}`,
    description: `${item.availableNow} of ${item.quantityTotal} unit(s) free right now${item.labName ? ` · ${item.labName}` : ""}. Requests are checked for clashes when you submit.`,
    confirmLabel: "Request booking",
    body: [
      field("Quantity", h("input", { class: "input", type: "number", name: "quantity", min: 1, max: item.quantityTotal, value: 1, required: true })),
      ...timeSlotFields(),
      purposeField(),
    ],
    onConfirm: async (form) => {
      const { booking } = await api.post("/api/bookings", {
        resourceType: "EQUIPMENT", resourceId: item.id, quantity: Number(form.get("quantity")),
        start: joinDateTime(form.get("date"), form.get("start")),
        end: joinDateTime(form.get("date"), form.get("end")),
        purpose: form.get("purpose"),
      });
      return booking;
    },
  });
}

export function reserveLabDialog(labs, preselectedId = null) {
  const select = h("select", { class: "input", name: "lab", required: true },
    labs.map((lab) => h("option", { value: String(lab.id), selected: lab.id === preselectedId },
      `${lab.code} · ${lab.name} (open ${lab.openTime}–${lab.closeTime})`)));
  return openDialog({
    title: "Reserve a lab",
    description: "The whole lab is reserved. The time must fit inside the lab's opening hours.",
    confirmLabel: "Reserve",
    body: [field("Lab", select), ...timeSlotFields(), purposeField()],
    onConfirm: async (form) => {
      const { booking } = await api.post("/api/bookings", {
        resourceType: "LAB", resourceId: Number(form.get("lab")), quantity: 1,
        start: joinDateTime(form.get("date"), form.get("start")),
        end: joinDateTime(form.get("date"), form.get("end")),
        purpose: form.get("purpose"),
      });
      return booking;
    },
  });
}

export function rejectBookingDialog(booking) {
  return openDialog({
    title: `Reject request #${booking.id}`,
    description: `${booking.userName} · ${booking.resourceName}. The reason is sent to the student.`,
    confirmLabel: "Reject request",
    tone: "danger",
    body: field("Reason", h("textarea", { class: "input", name: "reason", required: true, maxlength: 500,
                                           placeholder: "e.g. Reserved for the semester exam" })),
    onConfirm: async (form) => (await api.put(`/api/bookings/${booking.id}/reject`, { reason: form.get("reason") })).booking,
  });
}

// ------------------------------------------------------------- maintenance

export function reportProblemDialog(equipmentList, preselectedId = null) {
  const choices = equipmentList.filter((item) => item.status !== "RETIRED");
  const select = h("select", { class: "input", name: "equipment", required: true },
    choices.map((item) => h("option", { value: String(item.id), selected: item.id === preselectedId },
      `${item.name} (${item.assetTag})`)));
  const priority = h("select", { class: "input", name: "priority" },
    [["LOW", "Low: cosmetic, still usable"], ["MEDIUM", "Medium: partly working"],
     ["HIGH", "High: not usable"], ["CRITICAL", "Critical: unsafe / urgent"]]
      .map(([value, label]) => h("option", { value, selected: value === "MEDIUM" }, label)));
  return openDialog({
    title: "Report a problem",
    description: "High and critical problems take the equipment out of service immediately.",
    confirmLabel: "Send report",
    body: [field("Equipment", select), field("Priority", priority),
           field("What's wrong?", h("textarea", { class: "input", name: "description", required: true, maxlength: 1000 }))],
    onConfirm: async (form) => (await api.post("/api/maintenance", {
      equipmentId: Number(form.get("equipment")), priority: form.get("priority"), description: form.get("description"),
    })).ticket,
  });
}

export function resolveTicketDialog(ticket) {
  return openDialog({
    title: `Close ticket #${ticket.id}`,
    description: `${ticket.equipmentName}: ${ticket.description}`,
    confirmLabel: "Close ticket",
    body: [
      field("Outcome", h("select", { class: "input", name: "repaired" },
        h("option", { value: "yes" }, "Repaired: put the equipment back in service"),
        h("option", { value: "no" }, "Cannot be repaired: retire the equipment"))),
      field("Work done", h("textarea", { class: "input", name: "note", required: true, maxlength: 1000 })),
    ],
    onConfirm: async (form) => (await api.put(`/api/maintenance/${ticket.id}/resolve`, {
      note: form.get("note"), repaired: form.get("repaired") === "yes",
    })).ticket,
  });
}

// ===================================================== admin: equipment

const text = (name, props = {}) => h("input", { class: "input", name, ...props });

export function equipmentFormDialog(labs, item = null) {
  const labSelect = h("select", { class: "input", name: "labId" },
    h("option", { value: "" }, "No lab (store room)"),
    labs.map((lab) => h("option", { value: String(lab.id), selected: item?.labId === lab.id }, `${lab.code} · ${lab.name}`)));
  return openDialog({
    title: item ? `Edit ${item.name}` : "Add equipment",
    description: item ? "The status is changed separately (Change status) or by the maintenance workflow." : null,
    confirmLabel: item ? "Save changes" : "Add equipment",
    body: [
      h("div", { class: "form-row" },
        field("Asset tag", text("assetTag", { required: true, maxlength: 30, value: item?.assetTag ?? "", placeholder: "e.g. OSC-002" })),
        field("Quantity", text("quantityTotal", { type: "number", min: 0, max: 10000, required: true, value: String(item?.quantityTotal ?? 1) }))),
      field("Name", text("name", { required: true, maxlength: 100, value: item?.name ?? "" })),
      h("div", { class: "form-row" },
        field("Category", text("category", { required: true, maxlength: 50, value: item?.category ?? "", placeholder: "e.g. Electronics" })),
        field("Lab", labSelect)),
      field("Condition note", text("conditionNote", { maxlength: 500, value: item?.conditionNote ?? "" })),
    ],
    onConfirm: async (form) => {
      const payload = {
        assetTag: form.get("assetTag"), name: form.get("name"), category: form.get("category"),
        quantityTotal: Number(form.get("quantityTotal")), conditionNote: form.get("conditionNote"),
        labId: form.get("labId") ? Number(form.get("labId")) : null,
      };
      const result = item ? await api.put(`/api/equipment/${item.id}`, payload) : await api.post("/api/equipment", payload);
      return result.equipment;
    },
  });
}

export function equipmentStatusDialog(item) {
  const options = [["AVAILABLE", "Available"], ["DAMAGED", "Damaged"], ["UNDER_MAINTENANCE", "Under maintenance"],
                   ["RETIRED", "Retired (final: cannot be undone)"]].filter(([value]) => value !== item.status);
  return openDialog({
    title: `Change status of ${item.name}`,
    description: `Currently ${item.status.toLowerCase().replaceAll("_", " ")}. Only allowed changes are accepted ` +
                 "(e.g. a damaged item must be repaired before it is available again).",
    confirmLabel: "Change status",
    body: field("New status", h("select", { class: "input", name: "status" },
      options.map(([value, label]) => h("option", { value }, label)))),
    onConfirm: async (form) => (await api.put(`/api/equipment/${item.id}/status`, { status: form.get("status") })).equipment,
  });
}

// ========================================================== admin: labs

export function labFormDialog(lab = null) {
  return openDialog({
    title: lab ? `Edit ${lab.code}` : "Add a laboratory",
    confirmLabel: lab ? "Save changes" : "Add lab",
    body: [
      h("div", { class: "form-row" },
        field("Code", text("code", { required: true, maxlength: 20, value: lab?.code ?? "", placeholder: "e.g. CSL-103" })),
        field("Capacity", text("capacity", { type: "number", min: 1, max: 500, required: true, value: String(lab?.capacity ?? 30) }))),
      field("Name", text("name", { required: true, maxlength: 100, value: lab?.name ?? "" })),
      field("Building", text("building", { maxlength: 100, value: lab?.building ?? "" })),
      h("div", { class: "form-row" },
        field("Opens", text("openTime", { type: "time", required: true, value: lab?.openTime ?? "08:00" })),
        field("Closes", text("closeTime", { type: "time", required: true, value: lab?.closeTime ?? "18:00" }))),
      h("label", { class: "checkbox" }, h("input", { type: "checkbox", name: "active", checked: lab ? lab.active : true }),
        "Active (accepting bookings)"),
    ],
    onConfirm: async (form) => {
      const payload = {
        code: form.get("code"), name: form.get("name"), building: form.get("building"),
        capacity: Number(form.get("capacity")), openTime: form.get("openTime"), closeTime: form.get("closeTime"),
        active: form.get("active") === "on",
      };
      return (lab ? await api.put(`/api/labs/${lab.id}`, payload) : await api.post("/api/labs", payload)).lab;
    },
  });
}

// =================================================== admin: maintenance

export function assignTicketDialog(ticket, technicians) {
  return openDialog({
    title: `Assign ticket #${ticket.id}`,
    description: `${ticket.equipmentName}: ${ticket.description}`,
    confirmLabel: "Assign",
    body: field("Technician", h("select", { class: "input", name: "technician", required: true },
      technicians.filter((t) => t.active).map((t) => h("option", { value: String(t.id), selected: t.id === ticket.technicianId },
        `${t.fullName}${t.specialization ? ` · ${t.specialization}` : ""}`)))),
    onConfirm: async (form) => (await api.put(`/api/maintenance/${ticket.id}/assign`,
                                              { technicianId: Number(form.get("technician")) })).ticket,
  });
}

// ========================================================= admin: users

export function createUserDialog() {
  const role = h("select", { class: "input", name: "role" },
    [["STUDENT", "Student"], ["FACULTY", "Faculty"], ["TECHNICIAN", "Technician"], ["ADMIN", "Administrator"]]
      .map(([value, label]) => h("option", { value, selected: value === "FACULTY" }, label)));
  // Role-specific fields mirror the C++ classes: Student has rollNumber and
  // yearOfStudy, Faculty a designation, Technician a specialization.
  const studentFields = h("div", { class: "form-row" },
    field("Roll number", text("rollNumber", { maxlength: 30 })),
    field("Year of study", h("select", { class: "input", name: "yearOfStudy" }, [1, 2, 3, 4, 5].map((y) => h("option", { value: String(y) }, `Year ${y}`)))));
  const facultyField = field("Designation", text("designation", { maxlength: 100, placeholder: "e.g. Assistant Professor" }));
  const technicianField = field("Specialization", text("specialization", { maxlength: 100, placeholder: "e.g. Electronics" }));
  const showRoleFields = () => {
    studentFields.classList.toggle("hidden", role.value !== "STUDENT");
    facultyField.classList.toggle("hidden", role.value !== "FACULTY");
    technicianField.classList.toggle("hidden", role.value !== "TECHNICIAN");
  };
  role.addEventListener("change", showRoleFields);
  showRoleFields();

  return openDialog({
    title: "Add a user",
    description: "Share the initial password with the person securely; they can change it on their profile page.",
    confirmLabel: "Create account",
    body: [
      field("Role", role),
      field("Full name", text("fullName", { required: true, maxlength: 100 })),
      h("div", { class: "form-row" },
        field("Email", text("email", { type: "email", required: true, maxlength: 254 })),
        field("Department", text("department", { maxlength: 100 }))),
      studentFields, facultyField, technicianField,
      field("Initial password", text("password", { type: "password", required: true, minlength: 8, maxlength: 128, autocomplete: "new-password" }),
            "At least 8 characters with a letter and a digit"),
    ],
    onConfirm: async (form) => {
      const payload = { role: form.get("role"), fullName: form.get("fullName"), email: form.get("email"),
                        department: form.get("department"), password: form.get("password") };
      if (payload.role === "STUDENT") Object.assign(payload, { rollNumber: form.get("rollNumber"), yearOfStudy: Number(form.get("yearOfStudy")) });
      if (payload.role === "FACULTY") payload.designation = form.get("designation");
      if (payload.role === "TECHNICIAN") payload.specialization = form.get("specialization");
      return (await api.post("/api/users", payload)).user;
    },
  });
}