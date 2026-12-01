#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#define MAXP 1000
#define MAX_ID 16
#define MAX_SEGMENTS 1000000
#define MAX_QUEUE 1000000

typedef struct {
    char id[MAX_ID];
    int arrival, burst, priority;
    int remaining, start, completion, waiting, turnaround, response;
    int started, done;
} Process;

typedef struct {
    int process;
    int start, end;
} Segment;

static Process p[MAXP];
static Segment segments[MAX_SEGMENTS];
static int n, segment_count;

static void add_segment(int process, int start, int end) {
    if (end <= start) return;

    if (segment_count > 0) {
        Segment *last = &segments[segment_count - 1];
        if (last->process == process && last->end == start) {
            last->end = end;
            return;
        }
    }

    if (segment_count < MAX_SEGMENTS) {
        segments[segment_count++] = (Segment){process, start, end};
    }
}

static int all_done(void) {
    for (int i = 0; i < n; i++)
        if (!p[i].done) return 0;
    return 1;
}

static int next_arrival(void) {
    int next = INT_MAX;
    for (int i = 0; i < n; i++)
        if (!p[i].done && p[i].arrival < next)
            next = p[i].arrival;
    return next;
}

/* Deterministic tie-breaking: earlier arrival, then input order. */
static int tie_better(int a, int b) {
    if (b < 0) return 1;
    if (p[a].arrival != p[b].arrival)
        return p[a].arrival < p[b].arrival;
    return a < b;
}

static int choose_process(int time, const char *algorithm) {
    int best = -1;

    for (int i = 0; i < n; i++) {
        if (p[i].done || p[i].arrival > time ||
            p[i].remaining <= 0)
            continue;

        if (best < 0) {
            best = i;
            continue;
        }

        int choose = 0;

        if (strcmp(algorithm, "sjf") == 0) {
            if (p[i].burst < p[best].burst)
                choose = 1;
            else if (p[i].burst == p[best].burst)
                choose = tie_better(i, best);
        } else if (strcmp(algorithm, "srtf") == 0) {
            if (p[i].remaining < p[best].remaining)
                choose = 1;
            else if (p[i].remaining == p[best].remaining)
                choose = tie_better(i, best);
        } else if (strcmp(algorithm, "priority") == 0 ||
                   strcmp(algorithm, "priority_preemptive") == 0) {
            if (p[i].priority < p[best].priority)
                choose = 1;
            else if (p[i].priority == p[best].priority)
                choose = tie_better(i, best);
        } else if (strcmp(algorithm, "hrrn") == 0) {
            double ri = (double)(time - p[i].arrival +
                                 p[i].burst) / p[i].burst;
            double rb = (double)(time - p[best].arrival +
                                 p[best].burst) / p[best].burst;

            if (ri > rb) choose = 1;
            else if (ri == rb) choose = tie_better(i, best);
        } else {
            /* FCFS: oldest arrival, then input order. */
            choose = tie_better(i, best);
        }

        if (choose) best = i;
    }

    return best;
}

static void start_process(int i, int time) {
    if (!p[i].started) {
        p[i].started = 1;
        p[i].start = time;
        p[i].response = time - p[i].arrival;
    }
}

static int read_input(void) {
    char line[256];

    while (fgets(line, sizeof(line), stdin)) {
        if (line[0] == '\n' || line[0] == '\r') continue;
        if (n >= MAXP) return 0;

        char id[MAX_ID];
        int arrival, burst, priority;

        if (sscanf(line, "%15s %d %d %d",
                   id, &arrival, &burst, &priority) != 4)
            return 0;

        if (arrival < 0 || burst <= 0) return 0;

        for (int i = 0; i < n; i++)
            if (strcmp(p[i].id, id) == 0) return 0;

        strcpy(p[n].id, id);
        p[n].arrival = arrival;
        p[n].burst = burst;
        p[n].priority = priority;
        p[n].remaining = burst;
        p[n].start = -1;
        p[n].completion = 0;
        p[n].waiting = 0;
        p[n].turnaround = 0;
        p[n].response = 0;
        p[n].started = 0;
        p[n].done = 0;
        n++;
    }

    return n > 0;
}

static void run_nonpreemptive(const char *algorithm) {
    int time = 0;

    while (!all_done()) {
        int i = choose_process(time, algorithm);

        if (i < 0) {
            int next = next_arrival();
            if (next == INT_MAX) break;
            add_segment(-1, time, next);
            time = next;
            continue;
        }

        start_process(i, time);
        add_segment(i, time, time + p[i].remaining);
        time += p[i].remaining;
        p[i].remaining = 0;
        p[i].done = 1;
        p[i].completion = time;
    }
}

static void run_preemptive(const char *algorithm) {
    int time = 0;

    while (!all_done()) {
        int i = choose_process(time, algorithm);

        if (i < 0) {
            int next = next_arrival();
            if (next == INT_MAX) break;
            add_segment(-1, time, next);
            time = next;
            continue;
        }

        start_process(i, time);
        add_segment(i, time, time + 1);
        p[i].remaining--;
        time++;

        if (p[i].remaining == 0) {
            p[i].done = 1;
            p[i].completion = time;
        }
    }
}

static void run_round_robin(int quantum) {
    /*
     * static: a 4 MB array would overflow the 1 MB default stack
     * that Windows gives programs built with gcc or MSVC.
     */
    static int queue[MAX_QUEUE];
    int head = 0, tail = 0;
    int enqueued[MAXP] = {0};
    int time = 0;

    while (!all_done()) {
        /* Enqueue newly arrived processes in input order. */
        for (int i = 0; i < n; i++) {
            if (!enqueued[i] && !p[i].done &&
                p[i].arrival <= time) {
                if (tail >= MAX_QUEUE) {
                    fprintf(stderr, "Round Robin queue limit exceeded.\n");
                    exit(2);
                }
                queue[tail++] = i;
                enqueued[i] = 1;
            }
        }

        if (head == tail) {
            int next = next_arrival();
            if (next == INT_MAX) break;
            add_segment(-1, time, next);
            time = next;
            continue;
        }

        int i = queue[head++];
        if (p[i].done) continue;

        start_process(i, time);

        int slice = p[i].remaining < quantum
                    ? p[i].remaining : quantum;

        add_segment(i, time, time + slice);
        time += slice;
        p[i].remaining -= slice;

        /* New arrivals enter before the running process is requeued. */
        for (int j = 0; j < n; j++) {
            if (!enqueued[j] && !p[j].done &&
                p[j].arrival <= time) {
                if (tail >= MAX_QUEUE) {
                    fprintf(stderr, "Round Robin queue limit exceeded.\n");
                    exit(2);
                }
                queue[tail++] = j;
                enqueued[j] = 1;
            }
        }

        if (p[i].remaining == 0) {
            p[i].done = 1;
            p[i].completion = time;
        } else {
            if (tail >= MAX_QUEUE) {
                fprintf(stderr, "Round Robin queue limit exceeded.\n");
                exit(2);
            }
            queue[tail++] = i;
        }

        /*
         * Compact the queue occasionally to prevent tail overflow
         * during long workloads.
         */
        if (head > 500000 && head == tail) {
            head = tail = 0;
            memset(enqueued, 0, sizeof(enqueued));
            for (int j = 0; j < n; j++)
                if (p[j].done) enqueued[j] = 1;
        }
    }
}

static void output_json(const char *algorithm) {
    long long total_burst = 0;
    double total_wait = 0, total_turn = 0, total_response = 0;
    int last = 0;

    for (int i = 0; i < n; i++) {
        p[i].turnaround = p[i].completion - p[i].arrival;
        p[i].waiting = p[i].turnaround - p[i].burst;
        total_burst += p[i].burst;
        total_wait += p[i].waiting;
        total_turn += p[i].turnaround;
        total_response += p[i].response;
        if (p[i].completion > last) last = p[i].completion;
    }

    printf("{\"algorithm\":\"%s\",\"processes\":[", algorithm);

    for (int i = 0; i < n; i++) {
        if (i) printf(",");
        printf("{\"id\":\"%s\",\"arrival\":%d,\"burst\":%d,"
               "\"priority\":%d,\"start\":%d,\"completion\":%d,"
               "\"turnaround\":%d,\"waiting\":%d,\"response\":%d}",
               p[i].id, p[i].arrival, p[i].burst, p[i].priority,
               p[i].start, p[i].completion, p[i].turnaround,
               p[i].waiting, p[i].response);
    }

    printf("],\"segments\":[");

    for (int i = 0; i < segment_count; i++) {
        if (i) printf(",");
        if (segments[i].process < 0) {
            printf("{\"id\":\"IDLE\",\"start\":%d,\"end\":%d}",
                   segments[i].start, segments[i].end);
        } else {
            printf("{\"id\":\"%s\",\"start\":%d,\"end\":%d}",
                   p[segments[i].process].id,
                   segments[i].start, segments[i].end);
        }
    }

    printf("],\"metrics\":{\"avg_waiting\":%.4f,"
           "\"avg_turnaround\":%.4f,\"avg_response\":%.4f,"
           "\"cpu_utilization\":%.4f,\"throughput\":%.4f}}\n",
           total_wait / n, total_turn / n, total_response / n,
           last ? 100.0 * total_burst / last : 0.0,
           last ? (double)n / last : 0.0);
}

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "Usage: scheduler_engine algorithm quantum\n");
        return 2;
    }

    const char *algorithm = argv[1];
    int quantum = atoi(argv[2]);

    if (strcmp(algorithm, "rr") == 0 && quantum < 1) {
        fprintf(stderr, "Quantum must be positive.\n");
        return 2;
    }

    if (!read_input()) {
        fprintf(stderr, "Invalid process input.\n");
        return 2;
    }

    if (strcmp(algorithm, "fcfs") == 0 ||
        strcmp(algorithm, "sjf") == 0 ||
        strcmp(algorithm, "priority") == 0 ||
        strcmp(algorithm, "hrrn") == 0) {
        run_nonpreemptive(algorithm);
    } else if (strcmp(algorithm, "srtf") == 0 ||
               strcmp(algorithm, "priority_preemptive") == 0) {
        run_preemptive(algorithm);
    } else if (strcmp(algorithm, "rr") == 0) {
        run_round_robin(quantum);
    } else {
        fprintf(stderr, "Unknown scheduling algorithm.\n");
        return 2;
    }

    output_json(algorithm);
    return 0;
}