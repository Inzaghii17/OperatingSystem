# SimpleScheduler: A User-Space Process Scheduler in C

SimpleScheduler is a user-space process scheduler developed in C that demonstrates fundamental operating systems concepts. The system implements a preemptive round-robin scheduling algorithm and features a clean separation between the user interface and the core scheduling daemon. 🖥️

## 📋 Overview

This project simulates a basic operating system scheduler. It consists of two primary components:
1.  [cite_start]**SimpleShell**: A command-line interface for users to submit jobs and manage the scheduler's lifecycle[cite: 14].
2.  [cite_start]**SimpleScheduler**: A background daemon that enforces the scheduling policy on the submitted jobs[cite: 17].

[cite_start]Communication and synchronization between these processes are handled using classic POSIX IPC mechanisms: **Shared Memory** for a common state view, **Semaphores** for mutual exclusion, and **Signals** for process control[cite: 6].

---

## ✨ Features

* [cite_start]**Two-Process Architecture**: A modular design that separates the user-facing shell from the autonomous scheduling engine[cite: 12, 13].
* [cite_start]**Preemptive Round-Robin Scheduling**: Implements a fair-share RR algorithm with a configurable time quantum (`TSLICE`) and concurrency level (`NCPU`)[cite: 7, 22].
* [cite_start]**Dynamic Job Submission**: Users can submit new jobs at any time while the system is running[cite: 15, 67].
* [cite_start]**Robust IPC Protocol**: Uses shared memory for high-performance state sharing, semaphores to prevent race conditions, and signals for direct process control (`SIGSTOP`, `SIGCONT`)[cite: 31, 53, 56].
* [cite_start]**Graceful Shutdown**: On receiving `SIGINT` (Ctrl+C), the system ensures all running jobs complete their execution before cleaning up all IPC resources[cite: 16, 71, 75].
* [cite_start]**Seamless Job Control**: A unique `dummy_main.h` wrapper hijacks the `main` function of submitted jobs, allowing the scheduler to gain control *before* any user code executes, elegantly solving a critical race condition[cite: 94, 106].

---

## 🏗️ System Architecture

The system is composed of four key files:

* **`simpleshell.c`**: The entry point for the user. It's responsible for:
    * [cite_start]Parsing command-line arguments (`NCPU`, `TSLICE`)[cite: 15].
    * [cite_start]Creating and initializing shared memory and semaphores[cite: 64].
    * [cite_start]Launching `simplescheduler` as a daemon process[cite: 65].
    * [cite_start]Handling job submissions and system shutdown[cite: 67, 71].

* **`simplescheduler.c`**: The core scheduling engine. It operates in a perpetual loop to:
    * [cite_start]Sleep for the `TSLICE` duration to conserve CPU[cite: 18, 84].
    * [cite_start]Update the state of all jobs (running, waiting, terminated)[cite: 86, 87, 89].
    * [cite_start]Select up to `NCPU` ready jobs and resume them with `SIGCONT`[cite: 90].
    * [cite_start]Preempt running jobs with `SIGSTOP` after their time slice expires[cite: 86].

* [cite_start]**`shared.h`**: A common header file that defines the shared data structures used by both processes, including `job_slot_t` for job metadata and `shm_data_t` for the main job table[cite: 34].

* **`dummy_main.h`**: A critical header that must be included by user-submitted programs. [cite_start]It renames the user's `main` function and provides a new entry point that immediately calls `raise(SIGSTOP)`, pausing the job until the scheduler is ready for it[cite: 94, 97, 102].

---

## ⚙️ How to Compile and Run

### Prerequisites
* A C compiler (e.g., GCC)
* A POSIX-compliant operating system (e.g., Linux, macOS)

### 1. Compile the Scheduler and Shell
A `Makefile` can simplify this process.

```makefile
CFLAGS = -Wall -Werror -I.
LIBS = -lrt -pthread

all: simpleshell simplescheduler

simpleshell: simpleshell.c
	gcc $(CFLAGS) -o simpleshell simpleshell.c $(LIBS)

simplescheduler: simplescheduler.c
	gcc $(CFLAGS) -o simplescheduler simplescheduler.c $(LIBS)

clean:
	rm -f simpleshell simplescheduler *.o
