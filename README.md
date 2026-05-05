# Operating System Scheduler & Process Simulator

## 📌 Overview

This project is a simulation of a simplified operating system built in C. It demonstrates process management, memory allocation, scheduling algorithms, and synchronization using mutexes.

---

## ⚙️ System Features

### 🧩 Process Management

* Process creation and execution from program files
* Process Control Block (PCB) for each process
* States: Ready, Running, Blocked

### 🧠 Memory Management

* Simulated memory (60 words)
* Allocation of instructions, variables, and PCB
* Memory boundaries tracking per process

### ⏱️ Scheduling Algorithms

* First Come First Serve (FCFS)
* Round Robin (with configurable quantum)
* Multilevel Feedback Queue (MLFQ)

### 🔒 Synchronization

* Mutex implementation for:

  * User Input
  * User Output
  * File Access
* Blocking and unblocking mechanisms

### 📊 Simulation

* Cycle-by-cycle execution
* Instruction interpreter
* Process queues (Ready / Blocked)

### 🖥️ GUI (if implemented)

* Process visualization
* Memory viewer
* Scheduler controls
* Execution logs

---

## 🧠 Concepts Demonstrated

* Operating system design
* Process scheduling
* Memory management
* Concurrency and synchronization
* Low-level system simulation

---

## 🛠️ Tech Stack

* Language: C
* Build: Makefile

---

## ▶️ How to Run

```bash
make
./a.out
```

---

## 📁 Structure

* `main.c` → Entry point
* `scheduler` → Scheduling logic
* `memory` → Memory handling
* `gui` → Visualization (if included)

---

## 📌 Notes

* Built as part of an Operating Systems course
* Demonstrates core OS internals in a simplified environment
* Designed for educational simulation purposes
