# Resource manager library with deadlock detection and avoidance

A C library for multithreaded programs that manages a fixed set of resource types. Threads request and release resource instances through it, and it can either **detect deadlocks** or **avoid them** with a Banker's-algorithm safety check.

Project 3 for **CS 342 Operating Systems**, Bilkent University, Spring 2023.

## API (`rm.h`)

| Function | Purpose |
|---|---|
| `rm_init(p_count, r_count, r_exist[], avoid)` | Set up N threads and M resource types; `avoid = 1` turns on deadlock avoidance |
| `rm_thread_started(tid)`, `rm_thread_ended()` | Register and unregister a thread |
| `rm_claim(claim[])` | Declare a thread's maximum demand (avoidance mode) |
| `rm_request(request[])` | Request resources; blocks until they can be granted (and, in avoidance mode, until granting is safe) |
| `rm_release(release[])` | Release resources and wake waiting threads |
| `rm_detection()` | Return the number of deadlocked threads |
| `rm_print_state(msg)` | Print the existing, available, allocation, request, max and need matrices |

Synchronisation uses one `pthread` mutex and condition variables.

## Running

`app.c` is an example program that uses the library:

```bash
gcc -Wall -o app app.c rm.c -lpthread
./app 1   # with deadlock avoidance
./app 0   # without avoidance: deadlocks can occur and are reported by rm_detection()
```

## Team

Barış Tan Ünal, Mert Ünlü
