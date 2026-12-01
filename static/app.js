const $ = id => document.getElementById(id);

let processes = [];
let lastResult = null;
let waitingChart = null;
let turnaroundChart = null;

const sample = [
  { id: "P1", arrival: 0, burst: 5, priority: 2 },
  { id: "P2", arrival: 1, burst: 3, priority: 1 },
  { id: "P3", arrival: 2, burst: 2, priority: 3 },
  { id: "P4", arrival: 4, burst: 4, priority: 2 }
];

function escapeHtml(value) {
  return String(value).replace(/[&<>"']/g, char => ({
    "&": "&amp;", "<": "&lt;", ">": "&gt;",
    '"': "&quot;", "'": "&#39;"
  })[char]);
}

function notice(message, error = false) {
  $("notice").textContent = message;
  $("notice").classList.toggle("error", error);
}

function renderProcesses() {
  const tbody = $("processRows");
  tbody.innerHTML = "";

  processes.forEach((p, i) => {
    const tr = document.createElement("tr");
    tr.innerHTML = `
      <td><input aria-label="Process ID" data-i="${i}" data-k="id" value="${escapeHtml(p.id)}"></td>
      <td><input aria-label="Arrival time" type="number" min="0" data-i="${i}" data-k="arrival" value="${p.arrival}"></td>
      <td><input aria-label="Burst time" type="number" min="1" data-i="${i}" data-k="burst" value="${p.burst}"></td>
      <td><input aria-label="Priority" type="number" data-i="${i}" data-k="priority" value="${p.priority}"></td>
      <td><button class="delete-btn" data-delete="${i}" aria-label="Delete process">×</button></td>
    `;
    tbody.appendChild(tr);
  });

  tbody.querySelectorAll("input").forEach(input => {
    input.addEventListener("change", event => {
      const i = Number(event.target.dataset.i);
      const key = event.target.dataset.k;
      processes[i][key] = key === "id"
        ? event.target.value.trim()
        : Number(event.target.value);
    });
  });

  tbody.querySelectorAll("[data-delete]").forEach(button => {
    button.addEventListener("click", () => {
      processes.splice(Number(button.dataset.delete), 1);
      renderProcesses();
    });
  });
}

function validate() {
  if (processes.length < 1) throw Error("Add at least one process.");
  if (processes.length > 1000) throw Error("Maximum 1000 processes.");

  const ids = new Set();

  processes.forEach((p, i) => {
    if (!p.id || p.id.length > 15 || /\s/.test(p.id)) {
      throw Error(`Row ${i + 1}: ID must contain 1–15 non-space characters.`);
    }
    if (ids.has(p.id)) throw Error(`Row ${i + 1}: duplicate ID ${p.id}.`);
    ids.add(p.id);

    if (!Number.isInteger(p.arrival) || p.arrival < 0)
      throw Error(`Row ${i + 1}: arrival must be a non-negative integer.`);
    if (!Number.isInteger(p.burst) || p.burst <= 0)
      throw Error(`Row ${i + 1}: burst must be a positive integer.`);
    if (!Number.isInteger(p.priority))
      throw Error(`Row ${i + 1}: priority must be an integer.`);
  });
}

async function runSimulation() {
  try {
    validate();

    const quantum = Number($("quantum").value);
    if (!Number.isInteger(quantum) || quantum < 1)
      throw Error("Time quantum must be a positive integer.");

    notice("Running the C scheduling engine…");

    const response = await fetch("/api/schedule", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        algorithm: $("algorithm").value,
        quantum,
        processes
      })
    });

    const result = await response.json();
    if (!response.ok) throw Error(result.error || "Simulation failed.");

    lastResult = result;
    renderResults(result);
    notice(`Completed ${result.processes.length} processes using ${result.algorithm.toUpperCase()}.`);
  } catch (error) {
    notice(error.message, true);
  }
}

function renderResults(result) {
  const m = result.metrics;

  $("avgWaiting").textContent = Number(m.avg_waiting).toFixed(2);
  $("avgTurnaround").textContent = Number(m.avg_turnaround).toFixed(2);
  $("cpuUtil").textContent = Number(m.cpu_utilization).toFixed(1) + "%";
  $("throughput").textContent = Number(m.throughput).toFixed(3);
  $("timelineLabel").textContent = result.algorithm.toUpperCase() + " · COMPLETE";

  renderGantt(result.segments);

  const tbody = $("resultRows");
  tbody.innerHTML = "";

  result.processes.forEach(p => {
    const tr = document.createElement("tr");
    tr.innerHTML = `
      <td><b>${escapeHtml(p.id)}</b></td>
      <td>${p.start}</td>
      <td>${p.completion}</td>
      <td>${p.turnaround}</td>
      <td>${p.waiting}</td>
      <td>${p.response}</td>
    `;
    tbody.appendChild(tr);
  });

  if (waitingChart) waitingChart.destroy();
  if (turnaroundChart) turnaroundChart.destroy();

  const commonOptions = {
    responsive: true,
    plugins: { legend: { display: false } },
    scales: {
      y: { beginAtZero: true },
      x: { grid: { display: false } }
    }
  };

  const labels = result.processes.map(p => p.id);

  waitingChart = new Chart($("waitingChart"), {
    type: "bar",
    data: {
      labels,
      datasets: [{
        label: "Waiting time",
        data: result.processes.map(p => p.waiting),
        backgroundColor: "#b77b50",
        borderRadius: 5
      }]
    },
    options: commonOptions
  });

  turnaroundChart = new Chart($("turnaroundChart"), {
    type: "bar",
    data: {
      labels,
      datasets: [{
        label: "Turnaround time",
        data: result.processes.map(p => p.turnaround),
        backgroundColor: "#6f806b",
        borderRadius: 5
      }]
    },
    options: commonOptions
  });
}

function renderGantt(segments) {
  const gantt = $("gantt");
  const scale = $("timeScale");

  gantt.innerHTML = "";
  scale.innerHTML = "";

  if (!segments || !segments.length) {
    gantt.innerHTML = '<div class="empty">No timeline data.</div>';
    return;
  }

  const maxTime = segments[segments.length - 1].end;

  segments.forEach(segment => {
    const block = document.createElement("div");
    block.className = "gantt-segment" +
      (segment.id === "IDLE" ? " idle" : "");

    block.style.setProperty(
      "--duration",
      Math.max(1, segment.end - segment.start)
    );

    block.innerHTML = `
      <b>${escapeHtml(segment.id)}</b>
      <small>${segment.start} – ${segment.end}</small>
    `;
    gantt.appendChild(block);
  });

  scale.innerHTML =
    `<span>0</span><span>${Math.round(maxTime / 2)}</span><span>${maxTime}</span>`;
}

$("runBtn").addEventListener("click", runSimulation);

$("sampleBtn").addEventListener("click", () => {
  processes = sample.map(p => ({ ...p }));
  renderProcesses();
  notice("Sample workload loaded. Choose an algorithm and run the simulation.");
});

$("addBtn").addEventListener("click", () => {
  const ids = new Set(processes.map(p => p.id));
  let number = 1;
  while (ids.has("P" + number)) number++;

  processes.push({
    id: "P" + number,
    arrival: 0,
    burst: 1,
    priority: 1
  });

  renderProcesses();
});

$("csvFile").addEventListener("change", async event => {
  const file = event.target.files[0];
  if (!file) return;

  try {
    const form = new FormData();
    form.append("file", file);

    const response = await fetch("/api/import", {
      method: "POST",
      body: form
    });

    const result = await response.json();
    if (!response.ok) throw Error(result.error || "CSV import failed.");

    processes = result.processes;
    renderProcesses();
    validate();
    notice(`Imported ${processes.length} processes. Review them before running.`);
  } catch (error) {
    notice(error.message, true);
  } finally {
    event.target.value = "";
  }
});

$("exportBtn").addEventListener("click", async () => {
  if (!lastResult) {
    notice("Run a simulation before exporting.", true);
    return;
  }

  try {
    const response = await fetch("/api/export", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ rows: lastResult.processes })
    });

    if (!response.ok) throw Error("CSV export failed.");

    const blob = await response.blob();
    const url = URL.createObjectURL(blob);
    const anchor = document.createElement("a");
    anchor.href = url;
    anchor.download = "cpu_scheduling_results.csv";
    anchor.click();
    URL.revokeObjectURL(url);
  } catch (error) {
    notice(error.message, true);
  }
});

processes = sample.map(p => ({ ...p }));
renderProcesses();