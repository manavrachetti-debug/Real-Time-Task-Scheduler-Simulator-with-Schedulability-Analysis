# Software Design Document: Real-Time Task Scheduler Simulator

## 1. System Architecture & Module Breakdown
The system is partitioned into six cohesive library modules under `include/` and `src/`, orchestrated by `src/main.c`:

| Module | Header / Source | Responsibility |
| :--- | :--- | :--- |
| **Validation** | `validation.h` / `validation.c` | Domain constants, core data structures (`Task`, `TaskSet`, `StatusCode`), strict integer/string validation, and error-to-string mapping. |
| **File Handler** | `file_handler.h` / `file_handler.c` | Dynamic `TaskSet` lifecycle (`init`, `add`, `free`), CSV parsing (`parse_task_line`), and CSV file read/write operations. |
| **Priority Queue** | `priority_queue.h` / `priority_queue.c` | Generic array-backed binary min-heap (`Job` elements) parameterized by a `JobCompare` function pointer. |
| **Analysis** | `analysis.h` / `analysis.c` | CPU utilization, GCD/LCM hyperperiod calculation with overflow checks, Liu & Layland RMS bound, and schedulability verdicts. |
| **Scheduler** | `scheduler.h` / `scheduler.c` | Discrete-tick (`1 ms`) preemptive simulation engine supporting `POLICY_RMS` and `POLICY_EDF`, tracking jobs, preemptions, and misses. |
| **Report** | `report.h` / `report.c` | Stream-based (`FILE *`) formatting for task tables, analysis summaries, 50-column ASCII Gantt charts, and per-task statistics. |

---

## 2. Data Dictionary

### 2.1 Core Enumerations
- **`StatusCode`**: `STATUS_OK (0)`, `ERR_NULL_POINTER`, `ERR_INVALID_NUMBER`, `ERR_INVALID_NAME`, `ERR_INVALID_ID`, `ERR_INVALID_PERIOD`, `ERR_INVALID_EXEC_TIME`, `ERR_DUPLICATE_ID`, `ERR_TASK_LIMIT`, `ERR_EMPTY_TASKSET`, `ERR_FILE_OPEN`, `ERR_FILE_FORMAT`, `ERR_FILE_WRITE`, `ERR_MEMORY`, `ERR_HEAP_EMPTY`, `ERR_INVALID_POLICY`, `ERR_HYPERPERIOD_TOO_LARGE`.
- **`SchedPolicy`**: `POLICY_RMS` (Rate Monotonic Scheduling), `POLICY_EDF` (Earliest Deadline First).
- **`SchedVerdict`**: `VERDICT_GUARANTEED`, `VERDICT_INCONCLUSIVE_SIMULATE`, `VERDICT_NOT_SCHEDULABLE`.

### 2.2 Core Structures
| Struct | Field | Type | Description |
| :--- | :--- | :--- | :--- |
| **`Task`** | `id` | `int` | Unique positive task identifier (`>= 1`). |
| | `name` | `char[32]` | Alphanumeric/underscore task label (`1–31` chars + `\0`). |
| | `period_ms` | `int` | Periodic release interval in milliseconds (`1–1000`). |
| | `exec_time_ms` | `int` | Worst-Case Execution Time (WCET) (`1 <= exec_time_ms <= period_ms`). |
| **`TaskSet`** | `tasks` | `Task *` | Dynamically allocated array of tasks (starts at capacity `4`, grows up to `20`). |
| | `count` | `int` | Current number of valid tasks stored. |
| | `capacity` | `int` | Current allocated capacity of `tasks`. |
| **`Job`** | `task_index` | `int` | Zero-based index into `TaskSet.tasks`. |
| | `job_number` | `int` | Sequential instance number (`1, 2, ...`) of this task. |
| | `release_time` | `int` | Tick (ms) when the job became ready. |
| | `absolute_deadline` | `int` | Tick (ms) by which the job must complete (`release_time + period_ms`). |
| | `remaining_time` | `int` | Remaining CPU ticks required to finish execution. |
| | `period_ms` | `int` | Task period used for RMS priority comparison. |
| **`PriorityQueue`** | `items` | `Job *` | Dynamic binary min-heap array. |
| | `size` | `int` | Active number of jobs in the heap. |
| | `capacity` | `int` | Allocated heap capacity (doubles on overflow). |
| | `compare` | `JobCompare` | Function pointer `int (*)(const Job *, const Job *)` defining heap ordering. |
| **`SimulationResult`** | `timeline` | `int *` | Array of length `hyperperiod_ms` storing `task_index` (or `IDLE_TASK_INDEX = -1`) per tick. |
| | `stats` | `TaskStats *` | Per-task metrics (`jobs_released`, `jobs_completed`, `deadline_misses`, `total_response_time`, `max_response_time`). |
| | `total_deadline_misses` | `int` | Aggregate deadline misses across the hyperperiod. |
| | `context_switches` | `int` | Count of task-to-task or idle-to-task transitions. |
| | `busy_ms` / `idle_ms` | `int` | Total active CPU ticks and idle ticks. |

---

## 3. Function Design (Preconditions & Postconditions)

### 3.1 `validate_task(const Task *task)`
- **Precondition:** `task` points to a readable `Task` struct.
- **Postcondition:** Returns `STATUS_OK` iff `id > 0`, `name` is NUL-terminated within `MAX_NAME_LEN` containing only `[A-Za-z0-9_]`, `1 <= period_ms <= 1000`, and `1 <= exec_time_ms <= period_ms`; otherwise returns the specific `ERR_INVALID_*` code without mutating `task`.

### 3.2 `task_set_add(TaskSet *set, const Task *task)`
- **Precondition:** `set` is initialized via `task_set_init`; `task` is non-NULL.
- **Postcondition:** If `task` is valid, `set->count < MAX_TASKS (20)`, and `task->id` is unique, appends `*task` to `set->tasks` (doubling capacity via `realloc` if full) and increments `set->count`. On failure, `set` remains completely unmodified.

### 3.3 `pq_push(PriorityQueue *pq, const Job *job)` & `pq_pop(PriorityQueue *pq, Job *out)`
- **Precondition:** `pq` is initialized with a valid `compare` function; `job` / `out` are non-NULL.
- **Postcondition:** `pq_push` inserts `*job` and restores the min-heap invariant in $O(\log n)$ time via `sift_up`. `pq_pop` extracts the minimum-priority root into `*out` and restores the heap in $O(\log n)$ time via `sift_down`, or returns `ERR_HEAP_EMPTY` if `size == 0`.

### 3.4 `analyze_schedulability(const TaskSet *set, SchedPolicy policy, SchedAnalysis *out)`
- **Precondition:** `set` passes `validate_task_set`; `policy` is `POLICY_RMS` or `POLICY_EDF`; `out` is non-NULL.
- **Postcondition:** Populates `out->utilization`, `out->rms_bound`, `out->hyperperiod_ms`, and `out->verdict`:
  - `U > 1.0` -> `VERDICT_NOT_SCHEDULABLE`
  - `POLICY_EDF` and `U <= 1.0` -> `VERDICT_GUARANTEED`
  - `POLICY_RMS` and `U <= n(2^{1/n} - 1)` -> `VERDICT_GUARANTEED`
  - `POLICY_RMS` and `rms_bound < U <= 1.0` -> `VERDICT_INCONCLUSIVE_SIMULATE`

### 3.5 `simulate_schedule(const TaskSet *set, SchedPolicy policy, SimulationResult *result)`
- **Precondition:** `set` is valid and its hyperperiod satisfies `hyperperiod_ms <= MAX_HYPERPERIOD_MS (10000)`.
- **Postcondition:** Allocates `result->timeline` and `result->stats`, simulates ticks `t = 0 .. hyperperiod_ms - 1` preemptively, records every tick's executing task, and returns `STATUS_OK`. Caller releases memory via `free_simulation_result`.

---

## 4. Validation & File-Handling Plan
- **Input Sanitization:** All numeric CLI and CSV inputs pass through `parse_int_strict` (`strtol` base-10 with whitespace trimming and trailing-character rejection) rather than `atoi`/`scanf`.
- **Atomic CSV Loading:** `load_tasks_from_csv` strips optional UTF-8 BOM bytes (`0xEF 0xBB 0xBF`), skips `#` comments and header lines, validates every row before insertion, and resets `set->count = 0` with `error_line` set if any line fails—preventing partial/corrupted state.
- **Safe File Saving:** `save_tasks_to_csv` validates `set->count > 0` before opening the output file so an empty task set never overwrites existing data.

---

## 5. Control Flowcharts

### 5.1 Preemptive Tick Simulation Loop (`simulate_schedule`)
```text
[Start Tick t = 0]
       |
       v
[Check Deadlines at tick t] ---> (Any active/queued job with deadline == t?) --Yes--> [Increment deadline_misses]
       |
       v
[Release New Jobs] -----------> (t % task[i].period_ms == 0?) --Yes--> [Push new Job to Min-Heap]
       |
       v
[Preemption Check] -----------> (Heap top has higher priority than current job?) --Yes--> [Push current back, Pop top]
       |
       v
[Execute 1 ms Tick] ----------> (Active job exists?) --Yes--> [timeline[t] = task_index; remaining_time--]
       |                                               --No---> [timeline[t] = IDLE (-1); idle_ms++]
       v
[Job Completed?] -------------> (remaining_time == 0?) --Yes--> [Record response_time = (t + 1) - release_time]
       |
       v
[t++ < hyperperiod_ms?] --Yes--> (Loop back to Check Deadlines)
       | No
       v
[Free Heap & Return STATUS_OK]