# Locks, allocation and file operations on Bolt and Apollo

The `--system` workload follows the [string tests](byte_strings.md). Each QEMU guest runs the [test client](system_lab.c) inside the project interpreter during startup. The guest reads the project's own Mach-O executable at `/sbin/launchd`. The iOS 27 build 24A446 shared cache supplies the import inventory. These tests do not execute Apple's Core Foundation, libxpc or SpringBoard.

## Import comparison

| Provider | Strong imports in both images | Additional Core Foundation imports |
| --- | --- | --- |
| libsystem_platform | `os_unfair_lock_assert_owner`, `os_unfair_lock_lock`, `os_unfair_lock_lock_with_options`, `os_unfair_lock_unlock`, `os_unfair_recursive_lock_lock_with_options`, `os_unfair_recursive_lock_unlock` | `os_unfair_lock_assert_not_owner`, `os_unfair_lock_trylock` |
| libsystem_malloc | `free`, `malloc_size`, `malloc_type_calloc`, `malloc_type_malloc`, `malloc_type_realloc` | `malloc`, `realloc` |
| libsystem_kernel | `access`, `close`, `fcntl`, `fstat`, `fstatat`, `open`, `read`, `stat` | `openat` |

Core Foundation goes from 182 to 206 of 885 names and libxpc from 106 to 125 of 328. Both architectures have 90 missing shared strong imports, down from 109. These counts measure symbol coverage only. The project interpreter provides the functions in one binary. Loading Apple images against their original two-level library bindings is a separate step.

## Guest checks and limits

- The [lock adapter](system_api.c) uses Mach thread names, acquire and release operations, and XNU process-private unfair waits. The main thread locks twice. Both workers must fail a trylock, and at least one must mark contention before the main thread starts unlocking. One release keeps ownership. The second lets the workers complete 128 increments. The test checks both workers contributed and reacquires the free lock. The main thread retains its port through the client and drops the extra send right at shutdown. Scheduling hints are ignored.
- The [builder](../../apple_build.py) stages a copy of the pinned Apple wrapper source with five allocation functions visible to callers. The checked inputs and older modes keep their original visibility. The [callbacks](../callbacks.c) still require known test threads and cap allocations at 64 KiB. Type IDs do not select separate heaps. Size queries support null and live allocations from this allocator. Tests cross the arena to VM boundary, check both ends of a block after failed growth, verify zero fill and reject multiplication overflow. Five successful allocations and five frees are added to the main thread's totals.
- File calls use XNU system calls and thread-local errors. Absolute, directory-relative and descriptor metadata must agree. A duplicate descriptor reads the ARM64 CPU word after the original reads the Mach-O magic and closes. Close-on-exec flags remain independent. The checks cover missing paths, closed descriptors and unsupported commands. The adapter implements only `F_GETFD`, `F_SETFD`, `F_GETFL`, `F_SETFL` and `F_DUPFD`. File tests are read-only and do not cover cancellation or storage drivers.

## Verification

The [audit](../../frameworks.py) checks each strong import and provider against the cache. All 24 names must appear in the guest test object's external references, in the interpreter's global definitions and as branch targets. Each architecture rejects 91 removals of imports, definitions or calls and 86 changes to strength or provider. The transcript verifier checks the three new results on each of the three launches per boot.

## Paired results

Two independent builds on December 14, 2026 produced identical interpreters, system test objects, RAM disks, guest root images and measured library output. Both profiles used the same kernel and RAM disk within each architecture. The verifier rejected 2,172 altered transcripts per build.

| Profile | Architecture | CPU | Boots passed | Client launches |
| --- | --- | --- | ---: | ---: |
| Bolt | ARM64 | Cortex-A55 | 2/2 | 6 |
| Bolt | ARM64 | max | 2/2 | 6 |
| Apollo | ARM64 | Cortex-A76 | 2/2 | 6 |
| Apollo | ARM64 | max | 2/2 | 6 |
| Bolt | ARM64e | Cortex-A710 | 2/2 | 6 |
| Bolt | ARM64e | max | 2/2 | 6 |
| Apollo | ARM64e | Cortex-A710 | 2/2 | 6 |
| Apollo | ARM64e | max | 2/2 | 6 |

The prior `--strings` workload passed eight fresh regression boots. Its interpreter, root image and RAM disk matched the previous copies byte for byte on both architectures. No physical phones were tested.

## Remaining work

Of the 90 shared gaps, 24 are in libsystem_c, 22 in libsystem_kernel, 21 in the two Objective-C libraries, 10 in libdispatch and 13 in other libraries. The [separate class fixture](../../../dynprobe/class_runtime.c) already sends selected messages. The cumulative interpreter still needs class lookup, object allocation and message dispatch that work together with these locks and allocator callbacks.

## Reproduction

From the fork root with the [paired setup](../../../../../../paired-qemu.md) and private inputs available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --system
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --system
```

The paired runner includes this workload with `--startup`. Per-CPU serial logs, `summary.log`, `imports.tsv` and `shared-missing-imports.tsv` stay under `$lab/storage-lab/pac-kernel/apple-system`.
