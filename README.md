# MiniOS-Sim

CEN 302 Operating Systems term project: a C11 command-line simulator (`./minios`)
for CPU scheduling, thread synchronization, deadlocks and memory management.

## Build

Requires Ubuntu 24.04 with `gcc` and `make`.

```sh
make            # builds ./minios
make test       # runs the test cases in tests/
make asan       # AddressSanitizer + UBSan build
make tsan       # ThreadSanitizer build
```

## Module A: CPU scheduling

```sh
./minios sched -a fcfs tests/sched-io.txt              # Gantt chart, table, averages
./minios sched -a fcfs --trace tests/sched-io.txt      # every state transition
./minios sched -a rr -q 2 --csv tests/sched-rr.txt     # CSV only
./minios sched -a prio --aging 2 tests/sched-aging.txt # priority with aging
./minios sched -a srtf -c 1 tests/sched-preempt.txt    # 1 idle tick per context switch
./minios sched --compare -q 2 tests/sched-rr.txt       # all five policies in one table
```

Algorithms: `fcfs`, `sjf` (non-preemptive), `srtf`, `prio` (preemptive,
lower number wins, optional `--aging N`), `rr` (`-q`, default 4).

Input lines are `pid arrival priority burst...` with bursts alternating
CPU and I/O, starting and ending with CPU. Lines starting with `#` are
comments.

Design: `sched/sim.c` holds the one simulation loop; each policy in
`sched/policies.c` only supplies `pick_next`, `better` (preemption) and
optional `on_arrival` / `on_tick` hooks.

Choices where the brief leaves room:
- A context switch with `-c C` happens after dispatch: the process is
  RUNNING (so not counted as waiting) while the CPU spends C ticks shown
  as `IDLE`. Response time is measured to the dispatch tick.
- A process re-queued after its RR quantum with nobody else READY is
  dispatched again without a context switch.
- Aging lowers the priority number by one per N ticks of continuous
  waiting in READY; the count restarts when the process leaves READY.

## Layout

| Folder      | Contents                                   |
|-------------|--------------------------------------------|
| `src/`      | command parsing and shared utilities       |
| `sched/`    | Module A: process model and CPU scheduling |
| `sync/`     | Module B: synchronization (POSIX threads)  |
| `deadlock/` | Module C: Banker's algorithm, detection    |
| `mem/`      | Module D: contiguous allocation and paging |
| `run/`      | capstone                                   |
| `tests/`    | test inputs and expected outputs           |

## Status

- [x] Module A: scheduling (Milestone 1): five policies, trace, CSV, compare, 7 + 2 tests
- [ ] Module B: synchronization (Milestone 2)
- [ ] Module C: deadlocks (Milestone 2)
- [ ] Module D: memory (Final)
- [ ] Variant and capstone (Final)
