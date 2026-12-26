# MiniOS-Sim

CEN 302 Operating Systems term project: a C11 command-line simulator (`./minios`)
for CPU scheduling, thread synchronization, deadlocks and memory management.

**Variant:** v = 14, that is MLFQ scheduler, sleeping barber, buddy allocator
and clock page replacement. **Capstone:** option 1, integrated kernel (`run`).

## Build

Requires Ubuntu 24.04 with `gcc` and `make`.

```sh
make            # builds ./minios
make test       # runs the test cases in tests/
make asan       # AddressSanitizer + UBSan build
make tsan       # ThreadSanitizer build
```

If a ThreadSanitizer build stops with `unexpected memory mapping`, the kernel
uses more address randomization than gcc 13 supports. Turn it off for that one
command, without changing any system setting:

```sh
make tsan && RUN="setarch -R" make test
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

## Module B: synchronization

```sh
./minios sync race -t 4 -n 1000000                      # mutex: nothing lost
./minios sync race -t 4 -n 1000000 --unsafe             # lost updates
./minios sync pc -p 2 -c 2 -b 1 -n 20 --seed 3          # bounded buffer
./minios sync philo -n 5 -m 3 --strategy naive          # deadlock, exit status 2
./minios sync philo -n 5 -m 20 --strategy ordered       # safe: resource ordering
./minios sync philo -n 5 -m 20 --strategy waiter        # safe: n-1 seats
./minios sync barber -c 3 -n 20 --seed 1                # variant problem
```

`csem_t` (`sync/csem.c`) is a counting semaphore built from a mutex and a
condition variable; every problem above except `race` uses it. Random sleeps
shrink for large inputs so that each command ends within 30 seconds, and no
command runs more than 64 threads. The naive philosophers pause 10 ms between
their two forks, which makes the deadlock appear in practically every run.

## Module C: deadlocks

```sh
./minios deadlock bank tests/bank-brief.txt             # avoidance (Banker)
./minios deadlock detect tests/detect-victim.txt        # detection and recovery
```

Input: a line with the number of processes and of resource types, then the
sections `Total`, `Max`, `Allocation` (bank) or `Available`, `Allocation`,
`Request` (detect). A label line before a section and `T0`, `T1`, ... before
the rows are optional; without labels the order above is used. `bank` files
end with requests such as `REQ T1 1 0 2`.

## Module D: memory

```sh
./minios mem alloc -a best -m 100 tests/alloc-fits.txt          # first, best, worst
./minios mem alloc -a buddy -m 64 tests/alloc-buddy.txt         # variant allocator
./minios mem page -a lru -f 3 --pages --trace tests/page-brief.txt    # fifo, lru, opt
./minios mem page -a clock -f 3 --pages --trace tests/page-brief.txt  # variant
./minios mem page -a fifo -f 2 -p 100 tests/page-addr.txt       # address translation
```

Choices where the brief leaves room:
- The map is printed after every request, also after one that failed.
- A process holds at most one block. A second `A` for it, or an `F` for a
  process without memory, prints a `FAIL` line and counts as failed.
- References may be separated by spaces or lines, so the output of
  `variant N --refs` can be used directly.

## Bonus features

```sh
./minios mem alloc -a next -m 100 tests/alloc-fits.txt                    # next fit
./minios mem page -a lfu -f 3 --pages --trace tests/page-brief.txt        # LFU
./minios mem alloc -a first -m 100 --compact tests/alloc-compact.txt      # compaction
./minios mem page -a fifo -f 2 --pages --trace tests/page-rw.txt          # dirty pages
```

- Compaction runs only with `--compact`, when a request fails although
  enough memory is free in total.
- `R 5` and `W 5` mark a reference as a read or a write. Evicting a written
  page counts as a write-back; without marks the output has no such line.

## Personal variant

```sh
./minios variant 220201047              # v and the four picks (brief's example)
./minios variant 220201047 --workload   # scheduling input
./minios variant 220201047 --refs       # page reference string
```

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

- [x] Module A: scheduling (Milestone 1): five policies, trace, CSV, compare
- [x] Module B: synchronization (Milestone 2), including the sleeping barber
- [x] Module C: deadlocks (Milestone 2)
- [x] `variant` command (Milestone 2)
- [x] Module D: memory, with the buddy allocator and clock replacement (Final)
- [ ] Variant scheduler (MLFQ) and capstone (Final)
