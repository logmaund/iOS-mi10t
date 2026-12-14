# Apple early malloc and pthread thread-specific data

The `--libraries` mode adds two Apple source files to the [libkernel callback test](../callbacks.md). Both run inside each project interpreter under XNU. The iOS 27.0.1 shared cache stays read-only and supplies metadata. No code from the cache runs here.

## What runs

| Component | Apple source | Project support |
| --- | --- | --- |
| Early heap | [libmalloc-812.100.31](https://github.com/apple-oss-distributions/libmalloc/blob/c49dafa25f1efe8607701ae6014a663ad2ee437f/src/early_malloc.c) manages a 4 MiB arena with 16-byte units | XNU VM reservation with guard pages, locks, zeroing primitive, realloc copy and bounded fallback mappings |
| Thread-specific data (TSD) | [libpthread-514.100.2](https://github.com/apple-oss-distributions/libpthread/blob/a6c70ca0e544347a0377babf748f831577ec24f9/src/pthread_tsd.c) implements self lookup, keys, per-thread values and destructor iteration | Thread records and list, XNU worker startup and termination, locks and explicit cleanup calls |

[The builder](../../apple_build.py) pins both translation units and the early malloc header by SHA-256. It stages unmodified copies in the private build directory. Apple Clang compiles them against [the lab adapter](internal.h) with the early allocator enabled, its optional diagnostics excluded and nonlegacy thread keys selected. The host checks the source hashes, archive members, linked symbols, embedded interpreter and paired payloads.

## Checks in each launch

1. [The arena test](arena.c) checks the 16 KiB limit. Two freed 512-byte neighbors must form a single zeroed 1024-byte allocation, then split again while a third block retains its data.
2. [The key test](exercise.h) exhausts 256 configured keys, checks the extra request returns `EAGAIN`, and exercises invalid and recycled keys. Both workers and the main thread store distinct non-null values. Deletion and immediate reuse of one key must clear its value on all three live threads.
3. [The callbacks](../callbacks.c) route seven small requests to the early heap and two requests larger than 16 KiB to the project VM fallback. Both workers grow a main-thread buffer across the boundary and shrink it back. Prefix preservation, failed resize, failed `reallocf`, per-thread errors, cross-thread frees and stack reclamation are checked.
4. Each thread owns a separate heap allocation through a second key. Its destructor checks thread identity and the cleared slot, restores the value once, then frees it on the second call. Both workers finish first. The main thread must retain the sole remaining allocation across startup and client execution. Its cleanup must leave the heap with zero live blocks, zero live units and a reset bump pointer.

## Paired results

All eight boots passed on December 14, 2026. The host rejected 844 altered transcripts. In a separate check it rejected changes to all three staged inputs and three archive members on both architectures.

Each boot runs two overlapping clients and one fresh launch. Each profile uses the same kernel and RAM disk as its partner within each CPU pair.

| QEMU profile | ARM64 | ARM64e | Launches | Workers | Destructor calls |
| --- | --- | --- | ---: | ---: | ---: |
| Razer Phone 2 | Cortex-A55 and max | Cortex-A710 and max | 12 | 24 | 72 |
| Mi 10T | Cortex-A76 and max | Cortex-A710 and max | 12 | 24 | 72 |

These are single-vCPU tests. Full malloc zones, the Apple pthread object layout, Apple thread creation and join, and the prebuilt iOS libraries remain outside this workload. It does not start SpringBoard or test phone hardware.

The [thread lifecycle test](threads.md) adds Apple thread creation, exit and join to this workload.

## Reproduction

Use the [existing paired lab](../../../../../../paired-qemu.md) and the above source revisions under `$lab/xnu-12377-hakios-deps/{libmalloc,libpthread}`. From the fork root run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --libraries
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --libraries
```

The paired runner also includes this workload with `--startup`. The local logs, input inventory and summary live under `$lab/storage-lab/pac-kernel/apple-libs`.
