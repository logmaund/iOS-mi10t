# Malloc zones, mutexes and condition variables on XNU

The `--sync` workload extends [Apple thread creation and joining](threads.md). It adds two workers to each project client, during startup before the client constructors run. The worker pair shares a mutex and transfers allocations between threads. The parent checks the data after both workers exit.

## Paired results

Two independent builds passed all 16 boots on December 14, 2026. The zone and lifecycle objects, interpreters, root images and embedded RAM payloads were byte-identical for each architecture. The two runs produced matching library records. Each boot ran two overlapping clients and a fresh launch.

| QEMU profile | ARM64 | ARM64e | Launches across both runs | Joined zone results |
| --- | --- | --- | ---: | ---: |
| Razer Phone 2 | Cortex-A55 and max | Cortex-A710 and max | 24 | 48 |
| Mi 10T | Cortex-A76 and max | Cortex-A710 and max | 24 | 48 |

The host rejected 988 altered transcripts per run. A separate check on the preliminary build rejected modifications to each of three Apple source files, three generated includes and two archive members on both architectures.

## Code under test

[The builder](../../apple_build.py) selects intact function bodies from pinned Apple sources. The host checks input hashes, the generated sections, archive member bytes and linked symbols. All Apple inputs and generated sections stay in the private build directory.

| Apple source | Functions exercised | Project support |
| --- | --- | --- |
| [libmalloc malloc.c](https://github.com/apple-oss-distributions/libmalloc/blob/c49dafa25f1efe8607701ae6014a663ad2ee437f/src/malloc.c) | Default zone, allocation, calloc, realloc, free, ownership queries and batch operations | [Two SDK version 13 zone tables](zones.c), a fixed registry, type metadata and storage callbacks |
| [libpthread pthread_mutex.c](https://github.com/apple-oss-distributions/libpthread/blob/a6c70ca0e544347a0377babf748f831577ec24f9/src/pthread_mutex.c) | Ulock try, lock, unlock and contention paths | [Private lock storage](sync.h), thread port setup, atomic primitives and XNU wait and wake calls |
| [libpthread pthread_cond.c](https://github.com/apple-oss-distributions/libpthread/blob/a6c70ca0e544347a0377babf748f831577ec24f9/src/pthread_cond.c) | Signal, broadcast, relative ulock wait and completion with mutex reacquisition | Private condition state, ulock selection and XNU wait2 calls |

The default zone uses Apple's early allocator. The second zone manages up to eight anonymous VM mappings with a 64 KiB per-request limit. Access is serialized. Each worker receives one buffer created by the parent and keeps its original zone when resizing.

## Checks in one client

1. Request ten blocks from each zone. Require ten arena blocks and eight VM blocks. Check each base address, interior address and opposite zone. Reject a resize while the VM table is full and a resize beyond the early allocator limit. Verify the original bytes, error and live allocation count.
2. Free both batches through the fallback in Apple's batch-free routine. Reject multiplication overflow, check zeroed allocations, and verify a failed oversized realloc retains the original buffer.
3. Signal an empty condition, then require an actual timeout and reacquisition of the mutex. Both workers must get `EBUSY` while the parent owns the mutex. At least one must enter the contended XNU wait path.
4. Wait for both workers to register on the same condition. Issue one permit and signal once. Exactly one worker must consume it. Both workers must be waiting again before broadcast. Verify both complete, all waiters and signal counts drain, and the mutex returns to its unlocked state.
5. Verify that each worker preserves its 81-byte prefix while growing to 512 or 24,000 bytes. Check the per-thread allocation type on return. Hold the stacks until the last mapping is created, then join both workers, verify all ten stack and thread-record pages were released, check each result's zone and last byte, and free both results. The inherited client teardown also checks the early arena is empty.

## Limits

The experiment exercises source-built routines on a single virtual CPU. It uses project zone callbacks and the process-private noncancelable ulock paths. It does not implement general zone registration, Apple nano or scalable zones, all mutex attributes, cancellation, or multicore scheduling. The iOS shared cache stays read-only. The guest runs project clients.

The [dispatch workload](dispatch.md) uses these mutexes and condition variables for a two-worker scheduler.

## Run on the development Mac

Use the [paired lab](../../../../../../paired-qemu.md) with the [existing library source revisions](README.md#reproduction). From the fork root run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sync
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sync
```

The paired runner includes this mode with `--startup`. The logs and input inventory live under `$lab/storage-lab/pac-kernel/apple-sync`.
