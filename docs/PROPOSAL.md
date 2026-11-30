# Project Proposal: Real-Time Task Scheduler Simulator with Schedulability Analysis

## 1. Student & Course Information
- **Project Title:** Real-Time Task Scheduler Simulator with Schedulability Analysis
- **Student Name:** Manav Rachetti
- **Program:** Second Year B.Tech (SY B.Tech)
- **Language & Standard:** C11 (`-Wall -Wextra -Wpedantic -std=c11`) with Google Test (`C++17`)
- **Repository:** https://github.com/manavrachetti-debug/Real-Time-Task-Scheduler-Simulator-with-Schedulability-Analysis

## 2. Problem Statement & Target Users
Embedded and real-time systems—such as automotive ECUs, industrial controllers, and medical monitoring devices—must execute periodic tasks within strict timing deadlines. Manually verifying whether a set of periodic tasks will meet every deadline across an entire hyperperiod under different scheduling policies is error-prone and tedious.

**Target Users:**
- **Embedded Systems & RTOS Students:** Studying Rate Monotonic Scheduling (RMS), Earliest Deadline First (EDF), Liu & Layland utilization bounds, and hyperperiod Gantt timelines.
- **Firmware & Control Engineers:** Prototyping periodic task sets (sensor sampling, control loops, telemetry logging) before deploying to an RTOS.

## 3. Project Scope
### In-Scope
- Loading, saving, adding, and validating periodic real-time task sets via CSV files and an interactive CLI menu.
- Mathematical schedulability analysis for **RMS** (Liu & Layland bound $U \le n(2^{1/n} - 1)$) and **EDF** ($U \le 1.0$).
- Tick-by-tick preemptive simulation across one full hyperperiod ($\text{LCM}$ of task periods, up to `10,000 ms`).
- ASCII Gantt-style execution timeline generation and per-task response-time, context-switch, and deadline-miss statistics.
- Exporting formatted simulation reports to `.txt` log files (`rms_simulation_log.txt`, `edf_simulation_log.txt`).

### Out-of-Scope
- Aperiodic/sporadic task servers, resource-sharing protocols (Priority Inheritance / Priority Ceiling), and multi-core scheduling.
- Graphical GUI rendering (all visualization uses portable ASCII terminal/file formatting).

## 4. Functional Requirements
| ID | Requirement Description |
| :--- | :--- |
| **FR-01** | Load periodic task definitions (`id,name,period_ms,exec_time_ms`) from a CSV file while ignoring blank lines, comments (`#`), and UTF-8 BOM headers. |
| **FR-02** | Validate all task parameters strictly: positive unique integer IDs, alphanumeric/underscore names (`1–31` chars), periods in `[1, 1000] ms`, and `1 <= exec_time_ms <= period_ms`. |
| **FR-03** | Support interactive task entry, display of loaded tasks, and saving task sets back to CSV format. |
| **FR-04** | Compute total CPU utilization $U = \sum (C_i / T_i)$, hyperperiod $H = \text{LCM}(T_1, \dots, T_n)$, and theoretical schedulability verdicts (`GUARANTEED`, `INCONCLUSIVE_SIMULATE`, `NOT_SCHEDULABLE`). |
| **FR-05** | Simulate tick-by-tick preemptive scheduling under **Rate Monotonic Scheduling (RMS)** using a binary min-heap priority queue ordered by shortest period. |
| **FR-06** | Simulate tick-by-tick preemptive scheduling under **Earliest Deadline First (EDF)** using a binary min-heap priority queue ordered by earliest absolute deadline. |
| **FR-07** | Track job releases, completions, deadline misses, context switches, CPU busy/idle ticks, and average/maximum response times per task. |
| **FR-08** | Display and export full simulation reports (task table, schedulability analysis, 50-tick-per-row Gantt timeline, and statistics) to `stdout` and `.txt` files. |

## 5. Non-Functional Requirements
- **NFR-01 (Compiler Strictness):** Compiles cleanly under `gcc -Wall -Wextra -Wpedantic -std=c11` with zero warnings.
- **NFR-02 (Memory Safety):** All dynamic allocations (`malloc`/`realloc`) are checked for failure and freed deterministically with zero leaks.
- **NFR-03 (Modularity):** Clean separation across 6 header/source module pairs (`validation`, `file_handler`, `priority_queue`, `analysis`, `scheduler`, `report`) plus `main.c`.
- **NFR-04 (Portability):** Builds and runs on both Windows (MinGW) and Linux/WSL via a unified cross-platform `Makefile`.
- **NFR-05 (Automated Verification):** Verified via an automated Google Test (`gtest`) suite covering positive, negative, and boundary test cases.

## 6. High-Level Architecture & Workflow
```text
+-------------------+      +---------------------+      +--------------------+
|   tasks.csv /     | ---> |  file_handler.c &   | ---> |     analysis.c     |
|   CLI User Input  |      |    validation.c     |      | (U, LCM, Verdict)  |
+-------------------+      +---------------------+      +--------------------+
                                      |                            |
                                      v                            v
+-------------------+      +---------------------+      +--------------------+
|     report.c      | <--- |     scheduler.c     | <--- |  priority_queue.c  |
| (Gantt & Logs)    |      | (RMS / EDF Engine)  |      | (Binary Min-Heap)  |
+-------------------+      +---------------------+      +--------------------+