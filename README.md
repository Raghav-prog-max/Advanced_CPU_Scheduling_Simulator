# Advanced CPU Scheduling Simulator

A simulator for classic CPU scheduling algorithms. The scheduling engine is
written in **C**. A small **Python (Flask)** web app runs the engine and shows
the results in the browser as a Gantt chart, a results table and charts.

## Features

- **7 scheduling algorithms**

  | Algorithm | Preemptive | Picks the process with... |
  |---|---|---|
  | FCFS – First Come First Served | No | the earliest arrival |
  | SJF – Shortest Job First | No | the shortest burst time |
  | SRTF – Shortest Remaining Time First | Yes | the least remaining time |
  | Priority | No | the highest priority |
  | Priority (preemptive) | Yes | the highest priority |
  | Round Robin | Yes | the next turn in the queue, for one time quantum |
  | HRRN – Highest Response Ratio Next | No | the highest (waiting + burst) / burst |

- **Gantt timeline**, including idle time when no process is ready
- **Metrics**: average waiting, turnaround and response time, CPU utilization
  and throughput
- **Per-process results**: start, completion, turnaround, waiting and response
  time, plus bar charts of waiting and turnaround time
- **CSV import and export** of process lists and results

## How it works

```
Browser (HTML/CSS/JS)  ──JSON──▶  Flask app (app.py)  ──stdin──▶  C engine (engine.c)
                       ◀──JSON──                      ◀──JSON───
```

All scheduling happens in `engine.c`. `app.py` checks the input, runs the
compiled engine (`scheduler_engine`) and passes the engine's JSON output back
to the browser.

## Project structure

```
engine.c                   C scheduling engine
Makefile                   Builds the engine
app.py                     Flask web server and API
templates/index.html       Web page
static/app.js              Front-end logic, Gantt chart and charts
static/style.css           Styles
data/sample_processes.csv  Example process list
tests/test_engine.py       Unit tests for the C engine
requirements.txt           Python dependencies
```

## Requirements

- A C compiler: **gcc** or **clang**
  - Windows: install [MSYS2](https://www.msys2.org/), then in the
    *MSYS2 UCRT64* shell run `pacman -S mingw-w64-ucrt-x86_64-gcc make`
- **Python 3.9 or newer**
- An internet connection in the browser for the charts (Chart.js loads from a
  CDN). Everything else works offline.

## Build and run

### Linux / macOS

```bash
make                                   # builds ./scheduler_engine
python3 -m venv .venv
.venv/bin/pip install -r requirements.txt
.venv/bin/python app.py
```

### Windows

Build the engine in the MSYS2 UCRT64 shell (this creates
`scheduler_engine.exe`):

```bash
make
```

Without `make`, run gcc directly:

```bash
gcc -std=c11 -O2 engine.c -o scheduler_engine.exe
```

Then start the web app in PowerShell:

```powershell
python -m venv .venv
.venv\Scripts\pip install -r requirements.txt
.venv\Scripts\python app.py
```

Open **http://127.0.0.1:5000**, click **Load sample**, pick an algorithm and
click **Run simulation**.

## Using the C engine directly

The engine also works on its own from the command line:

```
scheduler_engine <algorithm> <quantum>
```

- `algorithm`: `fcfs`, `sjf`, `srtf`, `priority`, `priority_preemptive`, `rr`
  or `hrrn`
- `quantum`: time slice for Round Robin. It must be a positive number for
  `rr`; the other algorithms ignore it, but it must still be given.
- Input on stdin: one process per line, `ID arrival burst priority`

```bash
printf "P1 0 5 2\nP2 1 3 1\nP3 2 2 3\n" | ./scheduler_engine fcfs 2
```

The output is a single line of JSON with `processes`, `segments` (the Gantt
chart; idle time has the id `IDLE`) and `metrics`:

```
{"algorithm":"fcfs","processes":[{"id":"P1","arrival":0,"burst":5,"priority":2,"start":0,"completion":5,"turnaround":5,"waiting":0,"response":0}, ...],"segments":[...],"metrics":{...}}
```

If the input is invalid, the engine prints an error to stderr and exits with
code 2.

## Input rules

- **Priority:** a **lower number means higher priority** (1 runs before 3).
- **Ties:** the process that arrived first wins; if they arrived at the same
  time, the one listed first wins.
- **Round Robin:** processes that arrive during a time slice join the queue
  before the process that was just interrupted.
- **Process IDs:** 1–15 characters, no spaces, no `,` `;` or `"`, and each ID
  used once.
- **Times:** arrival time ≥ 0 and burst time > 0, whole numbers only.
- **Size:** 1 to 1000 processes.

### CSV format

Import files need this header (`priority` may be left empty, which means 0):

```csv
id,arrival,burst,priority
P1,0,5,2
P2,1,3,1
P3,2,2,3
P4,4,4,2
```

Export adds `start`, `completion`, `turnaround`, `waiting` and `response`
columns.

## Metrics

| Metric | Formula |
|---|---|
| Turnaround time | completion − arrival |
| Waiting time | turnaround − burst |
| Response time | first time on the CPU − arrival |
| CPU utilization | total burst time ÷ time the last process finishes × 100 |
| Throughput | number of processes ÷ time the last process finishes |

CPU utilization and throughput are measured from time 0, so idle time before
the first arrival counts against them.

## Tests

Build the engine first, then run:

```bash
python -m unittest discover -s tests -v
```

The tests check FCFS against hand-calculated results, check that SJF, SRTF and
Round Robin complete every process, check that idle time appears in the Gantt
chart, and check that invalid input is rejected.

## API

| Method | Path | Body | Returns |
|---|---|---|---|
| `POST` | `/api/schedule` | JSON: `algorithm`, `quantum`, `processes` (list of `id`, `arrival`, `burst`, `priority`) | The engine's JSON result |
| `POST` | `/api/import` | Form upload with a `file` field (CSV) | `{"processes": [...]}` |
| `POST` | `/api/export` | JSON: `rows` (result rows) | `cpu_scheduling_results.csv` |

Errors come back as `{"error": "..."}` with status 400 (bad input) or 500
(engine problem).
