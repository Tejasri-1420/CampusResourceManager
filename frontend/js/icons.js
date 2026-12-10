// frontend/js/icons.js
// A small set of line icons drawn as SVG on a 24x24 grid. Built with
// createElementNS (no innerHTML), so the strict Content-Security-Policy is happy.

const SVG_NS = "http://www.w3.org/2000/svg";

const ICONS = {
  dashboard: [["rect", { x: 3, y: 3, width: 7, height: 9, rx: 1.5 }], ["rect", { x: 14, y: 3, width: 7, height: 5, rx: 1.5 }],
              ["rect", { x: 14, y: 12, width: 7, height: 9, rx: 1.5 }], ["rect", { x: 3, y: 16, width: 7, height: 5, rx: 1.5 }]],
  box: [["path", { d: "M21 8l-9-5-9 5v8l9 5 9-5z" }], ["path", { d: "M3 8l9 5 9-5M12 13v8" }]],
  flask: [["path", { d: "M9 3h6M10 3v6l-5.6 9.6A2 2 0 0 0 6.1 21.5h11.8a2 2 0 0 0 1.7-2.9L14 9V3" }], ["path", { d: "M7.5 15h9" }]],
  calendar: [["rect", { x: 3, y: 5, width: 18, height: 16, rx: 2 }], ["path", { d: "M3 10h18M8 3v4M16 3v4" }]],
  wrench: [["path", { d: "M14.7 6.3a4 4 0 0 0-5.4 5.4L3 18l3 3 6.3-6.3a4 4 0 0 0 5.4-5.4l-2.5 2.5-2.8-.7-.7-2.8z" }]],
  bell: [["path", { d: "M6 8a6 6 0 0 1 12 0c0 7 3 8 3 8H3s3-1 3-8" }], ["path", { d: "M10 20a2 2 0 0 0 4 0" }]],
  user: [["circle", { cx: 12, cy: 8, r: 4 }], ["path", { d: "M4 21a8 8 0 0 1 16 0" }]],
  users: [["circle", { cx: 9, cy: 8, r: 4 }], ["path", { d: "M2 21a7 7 0 0 1 14 0M16 4a4 4 0 0 1 0 8M22 21a7 7 0 0 0-4-6.3" }]],
  logout: [["path", { d: "M9 21H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h4M16 17l5-5-5-5M21 12H9" }]],
  check: [["path", { d: "M20 6L9 17l-5-5" }]],
  x: [["path", { d: "M18 6L6 18M6 6l12 12" }]],
  alert: [["path", { d: "M12 3l10 18H2z" }], ["path", { d: "M12 10v4M12 17.5v.5" }]],
  info: [["circle", { cx: 12, cy: 12, r: 9 }], ["path", { d: "M12 11v5M12 7.5v.5" }]],
  plus: [["path", { d: "M12 5v14M5 12h14" }]],
  search: [["circle", { cx: 11, cy: 11, r: 7 }], ["path", { d: "M21 21l-4.3-4.3" }]],
  menu: [["path", { d: "M4 6h16M4 12h16M4 18h16" }]],
  chart: [["path", { d: "M4 20V10M10 20V4M16 20v-7M2 20h20" }]],
  clock: [["circle", { cx: 12, cy: 12, r: 9 }], ["path", { d: "M12 7v5l3 2" }]],
  activity: [["path", { d: "M22 12h-4l-3 9L9 3l-3 9H2" }]],
  shield: [["path", { d: "M12 3l8 3v6c0 5-3.5 8-8 9-4.5-1-8-4-8-9V6z" }]],
  key: [["circle", { cx: 8, cy: 15, r: 4 }], ["path", { d: "M11 12l9-9M17 6l3 3" }]],
  inbox: [["path", { d: "M22 12h-6l-2 3h-4l-2-3H2" }], ["path", { d: "M5.5 5h13L22 12v6a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2v-6z" }]],
  arrowRight: [["path", { d: "M5 12h14M13 6l6 6-6 6" }]],
  refresh: [["path", { d: "M21 12a9 9 0 1 1-3-6.7L21 8M21 3v5h-5" }]],
  play: [["path", { d: "M7 4l13 8-13 8z" }]],
  layers: [["path", { d: "M12 3l9 5-9 5-9-5z" }], ["path", { d: "M3 13l9 5 9-5" }]],
};

// icon("bell") -> <svg class="icon">...</svg>; extraClass e.g. "lg".
export function icon(name, extraClass = "") {
  const svg = document.createElementNS(SVG_NS, "svg");
  svg.setAttribute("viewBox", "0 0 24 24");
  svg.setAttribute("class", `icon ${extraClass}`.trim());
  svg.setAttribute("aria-hidden", "true");
  for (const [tag, attributes] of ICONS[name] ?? ICONS.info) {
    const shape = document.createElementNS(SVG_NS, tag);
    for (const [key, value] of Object.entries(attributes)) shape.setAttribute(key, String(value));
    svg.append(shape);
  }
  return svg;
}
