# Thread creation, exit and join on XNU

The `--threads` mode extends [the early malloc and TSD test](README.md). Each client starts two additional workers through Apple's source-built `pthread_create`. One returns normally and the other calls `pthread_exit`. The main thread calls `pthread_join` for each, checks all 193 bytes of each heap result after stack reclamation and releases both allocations.

## Paired results

All eight QEMU boots passed on December 14, 2026. A second build produced byte-identical interpreters, root images and RAM payloads. All eight repeat boots matched the first run’s library records. The host rejected 916 altered transcripts per run. The counts below cover only the additional workers in one run. Each boot includes two overlapping clients and a fresh launch.

| Profile | ARM64 | ARM64e | Client launches | Successful joins | Injected creation failures |
| --- | --- | --- | ---: | ---: | ---: |
| Bolt, Razer Phone 2 | Cortex-A55 and max | Cortex-A710 and max | 12 | 24 | 12 |
| Apollo, Mi 10T | Cortex-A76 and max | Cortex-A710 and max | 12 | 24 | 12 |

## Timing and ownership checks

1. A main-thread self join must return `EDEADLK`. The adapter then forces one `EAGAIN` after insertion into Apple's thread list. The test checks the null output handle, restored list and count, and reclamation of all five pages.
2. Both workers allocate a result from the early malloc arena and install a thread-specific value. They wait until the main thread enters the first join's XNU wait adapter. The second worker attempts to join the same thread and must receive `EINVAL`.
3. The second worker calls `pthread_exit` with two stacked cleanup handlers. Their order must be last-in, first-out. The TSD destructor then runs twice after restoring its value once. The first worker waits for those callbacks and returns its result normally. Its destructor also runs twice.
4. The first join exercises Apple's wait path. Before the second join the test checks that the four stack pages are gone and the exited thread record remains available. The second join must reclaim that last page. The test also checks all five pages for the first worker. The parent performs no new mappings during these checks.
5. A lookup of either retired handle must return `ESRCH` in this adapter. This check is specific to the lab's thread registry. The main thread must be the sole remaining entry. The inherited allocator checks require an empty arena after client cleanup.

## Which code runs

[The builder](../../apple_build.py) checks SHA-256 hashes and selects complete function bodies with their notices from Apple's libpthread-514.100.2 [pthread.c](https://github.com/apple-oss-distributions/libpthread/blob/a6c70ca0e544347a0377babf748f831577ec24f9/src/pthread.c) and [pthread_cancelable.c](https://github.com/apple-oss-distributions/libpthread/blob/a6c70ca0e544347a0377babf748f831577ec24f9/src/pthread_cancelable.c). The generated includes stay in the private build directory. The host rechecks their bytes, the archived object and the linked entry points.

Apple's code manages thread list insertion and rollback, start routine invocation, exit handlers, TSD cleanup, termination, join decisions and result delivery. [The adapter](lifecycle.c) supplies the private thread layout, default attributes, list locking and lookup, VM and kernel calls, and the entry bridge that installs the TSD base. Stacks belong to the runtime. The wait and wake calls use XNU unfair locks.

The tested path covers default joinable threads and noncancelable joins on one virtual CPU per guest. Detached threads, cancellation requests, caller-provided stacks, scheduling attributes and full Apple ABI compatibility remain untested. The shared cache stays read-only. The guest runs the project interpreter and clients with these source-built functions.

The [zone and synchronization test](sync.md) adds a second pair of workers using these same lifecycle functions.

## Reproduction

From the fork root with the [paired lab](../../../../../../paired-qemu.md) and [source inputs](README.md#reproduction) in place, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --threads
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --threads
```

The paired runner includes this workload with `--startup`. Results live under `$lab/storage-lab/pac-kernel/apple-threads`.
