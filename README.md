# Real-Time Task Scheduler Simulator with Schedulability Analysis

A modular, menu-driven **C11** command-line simulator for periodic real-time task sets. It performs theoretical schedulability checks (**Liu & Layland utilization bound** and **hyperperiod LCM analysis**) and executes tick-by-tick preemptive simulations under **Rate Monotonic Scheduling (RMS)** and **Earliest Deadline First (EDF)**, generating ASCII Gantt timelines, response-time statistics, and persistent `.txt` execution logs.

- **Repository:** https://github.com/manavrachetti-debug/Real-Time-Task-Scheduler-Simulator-with-Schedulability-Analysis
- **Author:** Manav Rachetti (Second Year B.Tech)

---

## Table of Contents
1. [Project Overview](#1-project-overview)
2. [Prerequisites & Toolchain](#2-prerequisites--toolchain)
3. [Folder Structure](#3-folder-structure)
4. [Module Descriptions](#4-module-descriptions)
5. [Core C Concepts Used](#5-core-c-concepts-used)
6. [Coding Standards & Compiler Flags](#6-coding-standards--compiler-flags)
7. [Build, Run & Test Instructions](#7-build-run--test-instructions)
8. [Sample CSV Input](#8-sample-csv-input)
9. [Sample Simulation Output](#9-sample-simulation-output)
10. [Error-Handling Summary](#10-error-handling-summary)
11. [Known Limitations](#11-known-limitations)
12. [Future Enhancements](#12-future-enhancements)

---

## 1. Project Overview
Embedded real-time systems require deterministic guarantees that every periodic task completes before its deadline. This simulator bridges theory and execution:
- **Theoretical Analysis:** Computes total CPU utilization $U = \sum_{i=1}^{n} \frac{C_i}{T_i}$, the Liu & Layland RMS bound $U_{\text{RMS}} = n(2^{1/n} - 1)$, and the hyperperiod $H = \text{LCM}(T_1, \dots, T_n)$ to classify task sets as `GUARANTEED`, `INCONCLUSIVE_SIMULATE`, or `NOT_SCHEDULABLE`.
- **Preemptive Tick Simulation:** Simulates every `1 ms` tick across $[0, H)$ using a binary min-heap priority queue, tracking job releases, preemptions, context switches, deadline misses, and response times.

---

## 2. Prerequisites & Toolchain
- **C Compiler:** `gcc` (MinGW-w64 on Windows or GCC on Linux/WSL) supporting **C11** (`-std=c11`).
- **C++ Compiler & Test Framework:** `g++` supporting **C++17** (`-std=c++17`) and **Google Test (`libgtest`)** for automated unit testing.
- **Build Tool:** `mingw32-make` (Windows) or `make` (Linux/WSL).

---

## 3. Folder Structure
```text
Real-Time-Task-Scheduler-Simulator-with-Schedulability-Analysis/
├── docs/
│   ├── DESIGN.md                  # Architecture, data dictionary, function specs & test plan
│   └── PROPOSAL.md                # Requirements, scope, workflow & C concepts
├── include/
│   ├── analysis.h                 # Utilization, hyperperiod LCM & schedulability verdict API
│   ├── file_handler.h             # Dynamic TaskSet management & CSV I/O API
│   ├── priority_queue.h           # Binary min-heap priority queue API
│   ├── report.h                   # Stream-based Gantt chart & report formatting API
│   ├── scheduler.h                # RMS & EDF discrete-tick simulation engine API
│   └── validation.h               # Domain constants, structs, StatusCode enum & validators
├── src/
│   ├── analysis.c                 # Schedulability math & GCD/LCM overflow protection
│   ├── file_handler.c             # CSV parser, dynamic array growth & file persistence
│   ├── main.c                     # Interactive CLI menu & user workflow controller
│   ├── priority_queue.c           # Binary min-heap implementation with JobCompare callback
│   ├── report.c                   # Console & file report writer (50-tick Gantt rows)
│   ├── scheduler.c                # Preemptive tick simulation loop & metrics tracking
│   └── validation.c               # Strict input parsing & error message mapping
├── tests/
│   └── test_scheduler.cpp         # Google Test suite (12 unit tests across all modules)
├── tasks.csv                      # Default sample periodic task set
├── Makefile                       # Cross-platform build, test & clean automation
└── README.md                      # Project documentation