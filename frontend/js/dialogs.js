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
