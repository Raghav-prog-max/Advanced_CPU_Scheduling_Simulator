from flask import Flask, render_template, request, jsonify, send_file
from pathlib import Path
import csv
import io
import os
import subprocess

ROOT = Path(__file__).resolve().parent
# Compilers on Windows add ".exe" to the output file name.
ENGINE = ROOT / ("scheduler_engine.exe" if os.name == "nt" else "scheduler_engine")

app = Flask(__name__)

ALGORITHMS = {
    "fcfs", "sjf", "srtf", "priority",
    "priority_preemptive", "rr", "hrrn"
}


@app.get("/")
def home():
    return render_template("index.html")


@app.post("/api/schedule")
def schedule():
    data = request.get_json(silent=True) or {}
    algorithm = str(data.get("algorithm", "fcfs")).lower()
    processes = data.get("processes", [])
    quantum = data.get("quantum", 2)

    if algorithm not in ALGORITHMS:
        return jsonify(error="Unknown algorithm."), 400
    if not isinstance(processes, list) or not 1 <= len(processes) <= 1000:
        return jsonify(error="Enter between 1 and 1000 processes."), 400
    if not isinstance(quantum, int) or isinstance(quantum, bool) or quantum < 1:
        return jsonify(error="Quantum must be a positive integer."), 400
    if not ENGINE.exists():
        return jsonify(error="C engine not built. Run make first."), 500

    seen = set()
    lines = []

    for row, process in enumerate(processes, 1):
        try:
            pid = str(process["id"]).strip()
            arrival = int(process["arrival"])
            burst = int(process["burst"])
            priority = int(process.get("priority", 0))
        except (KeyError, TypeError, ValueError):
            return jsonify(error=f"Row {row}: invalid or missing data."), 400

        if not pid or len(pid) > 15 or any(c.isspace() for c in pid):
            return jsonify(error=f"Row {row}: ID must be 1–15 non-space characters."), 400
        if any(c in pid for c in ',;"'):
            return jsonify(error=f"Row {row}: ID contains an unsupported character."), 400
        if pid in seen:
            return jsonify(error=f"Row {row}: duplicate process ID {pid}."), 400
        if arrival < 0 or burst <= 0:
            return jsonify(error=f"Row {row}: arrival must be >= 0 and burst > 0."), 400

        seen.add(pid)
        lines.append(f"{pid} {arrival} {burst} {priority}")

    try:
        result = subprocess.run(
            [str(ENGINE), algorithm, str(quantum)],
            input="\n".join(lines) + "\n",
            capture_output=True,
            text=True,
            timeout=10,
            check=False,
        )
    except (OSError, subprocess.TimeoutExpired) as exc:
        return jsonify(error=f"Could not run C engine: {exc}"), 500

    if result.returncode != 0:
        return jsonify(error=result.stderr.strip() or "Scheduling failed."), 500

    import json
    try:
        return jsonify(json.loads(result.stdout))
    except json.JSONDecodeError:
        return jsonify(error="The C engine returned invalid JSON."), 500


@app.post("/api/import")
def import_csv():
    uploaded = request.files.get("file")
    if not uploaded or not uploaded.filename:
        return jsonify(error="Select a CSV file."), 400

    try:
        text = uploaded.stream.read().decode("utf-8-sig")
        reader = csv.DictReader(io.StringIO(text))
        if not reader.fieldnames:
            return jsonify(error="CSV file has no header."), 400

        reader.fieldnames = [name.strip().lower() for name in reader.fieldnames]
        required = {"id", "arrival", "burst", "priority"}
        if not required.issubset(reader.fieldnames):
            return jsonify(error="Headers must be id,arrival,burst,priority."), 400

        rows = []
        for row_number, row in enumerate(reader, start=2):
            try:
                rows.append({
                    "id": (row.get("id") or "").strip(),
                    "arrival": int(row["arrival"]),
                    "burst": int(row["burst"]),
                    "priority": int(row.get("priority") or 0),
                })
            except (ValueError, TypeError):
                return jsonify(error=f"CSV row {row_number}: invalid numeric value."), 400

        if not rows:
            return jsonify(error="CSV has no process rows."), 400
        return jsonify(processes=rows)

    except UnicodeDecodeError:
        return jsonify(error="File must be a UTF-8 CSV."), 400


@app.post("/api/export")
def export_csv():
    data = request.get_json(silent=True) or {}
    rows = data.get("rows", [])

    output = io.StringIO()
    writer = csv.writer(output)
    writer.writerow([
        "id", "arrival", "burst", "priority", "start",
        "completion", "turnaround", "waiting", "response"
    ])

    for p in rows:
        writer.writerow([
            p.get("id", ""), p.get("arrival", ""),
            p.get("burst", ""), p.get("priority", ""),
            p.get("start", ""), p.get("completion", ""),
            p.get("turnaround", ""), p.get("waiting", ""),
            p.get("response", "")
        ])

    memory = io.BytesIO(output.getvalue().encode("utf-8"))
    memory.seek(0)
    return send_file(
        memory,
        mimetype="text/csv",
        as_attachment=True,
        download_name="cpu_scheduling_results.csv"
    )


if __name__ == "__main__":
    app.run(host="127.0.0.1", port=5000, debug=False)