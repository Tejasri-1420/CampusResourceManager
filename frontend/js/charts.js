// frontend/js/charts.js
// Chart.js is loaded only when a chart is actually shown. The <script> tag is
// pinned to an exact version AND an integrity hash (Subresource Integrity):
// if the CDN ever served a different file, the browser would refuse to run it.

const CHART_JS = {
  src: "https://cdn.jsdelivr.net/npm/chart.js@4.4.1/dist/chart.umd.min.js",
  integrity: "sha384-9nhczxUqK87bcKHh20fSQcTGD4qq5GhayNYSYWqwBkINBhOfQLg/P5HG5lF1urn4",
};

let loading = null;
function loadChartJs() {
  if (window.Chart) return Promise.resolve(window.Chart);
  loading ??= new Promise((resolve, reject) => {
    const script = document.createElement("script");
    script.src = CHART_JS.src;
    script.integrity = CHART_JS.integrity;
    script.crossOrigin = "anonymous";
    script.onload = () => resolve(window.Chart);
    script.onerror = () => { loading = null; reject(new Error("Charts could not be loaded (offline?)")); };
    document.head.append(script);
  });
  return loading;
}

// Colours come from the CSS design tokens so charts match the theme.
function token(name) {
  return getComputedStyle(document.documentElement).getPropertyValue(name).trim();
}

function canvasIn(container) {
  const canvas = document.createElement("canvas");
  container.replaceChildren(canvas);
  return canvas;
}

export async function barChart(container, labels, values, { suffix = "", max, label = "" } = {}) {
  const Chart = await loadChartJs();
  const muted = token("--text-muted");
  const grid = token("--border");
  return new Chart(canvasIn(container), {
    type: "bar",
    data: { labels, datasets: [{ label, data: values, backgroundColor: token("--accent"), borderRadius: 6, maxBarThickness: 28 }] },
    options: {
      indexAxis: "y",
      maintainAspectRatio: false,
      plugins: { legend: { display: false }, tooltip: { callbacks: { label: (item) => `${item.raw}${suffix}` } } },
      scales: {
        x: { min: 0, max, ticks: { color: muted, callback: (value) => `${value}${suffix}` }, grid: { color: grid } },
        y: { ticks: { color: muted }, grid: { display: false } },
      },
    },
  });
}

export async function doughnutChart(container, labels, values) {
  const Chart = await loadChartJs();
  return new Chart(canvasIn(container), {
    type: "doughnut",
    data: {
      labels,
      datasets: [{
        data: values,
        backgroundColor: [token("--danger"), token("--warning"), token("--info"), token("--text-faint")],
        borderColor: token("--surface"),
        borderWidth: 3,
      }],
    },
    options: {
      maintainAspectRatio: false,
      cutout: "62%",
      plugins: { legend: { position: "bottom", labels: { color: token("--text-muted"), boxWidth: 12 } } },
    },
  });
}
