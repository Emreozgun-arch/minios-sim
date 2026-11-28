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

- [ ] Module A: scheduling (Milestone 1)
- [ ] Module B: synchronization (Milestone 2)
- [ ] Module C: deadlocks (Milestone 2)
- [ ] Module D: memory (Final)
- [ ] Variant and capstone (Final)
