# Allocation and thread callbacks during libkernel startup

The `--callbacks` workload extends [Mach initialization](README.md) in the project interpreters. Every process checks the iOS 27.0.1 cache metadata, installs a version 5 callback table through Apple's `__libkernel_init`, and exercises the table after the fork check and before running project constructors.

## Paired results

All eight boots passed on December 14, 2026. The two clients and the restart in each boot produced 24 successful launches with 48 worker lifetimes. The host rejected 796 altered transcripts.

| Profile | ARM64 | ARM64e | Client launches | Allocations and frees |
| --- | --- | --- | ---: | ---: |
| Razer Phone 2 | Cortex-A55 and max | Cortex-A710 and max | 12/12 | 108/108 |
| Mi 10T | Cortex-A76 and max | Cortex-A710 and max | 12/12 | 108/108 |

## Code under test

[The builder](../apple_build.py) pins the local XNU source files by SHA-256. Clang compiles Apple's unchanged `_libc_funcptr.c` into LLVM bitcode. The translation unit defines libc functions, so the build avoids SDK macros that would replace their declarations. LLVM selects ten functions for the bootstrap archive. The host checks the selected object's exported names, its one external reference to the libkernel table and its exact bytes in the archive. It also checks the linked interpreter symbols.

| Apple source functions | What the guest exercises |
| --- | --- |
| `malloc`, `free`, `realloc`, `reallocf` | Ordinary allocation, zero size, resizing and both failure contracts |
| `malloc_type_malloc`, `malloc_type_realloc`, `malloc_type_free` | Dispatch through the version 5 callbacks with a checked type ID |
| `_pthread_set_self` | The empty libsyscall hook used during Mach startup |
| `pthread_current_stack_contains_np`, `_pthread_clear_qos_tsd` | Worker stack ranges, overflow, a foreign address and clearing the worker's QoS slot |

[The project callbacks](callbacks.c) use private anonymous XNU mappings with a 64 KiB limit per request and one 16-byte header per allocation. Each worker has a 64 KiB usable stack in a five-page mapping. The main thread and workers each install their own thread-specific data (TSD) base. Apple's inline TSD accessors read the self, error and QoS slots. The test checks thread identity using XNU thread IDs and rejects duplicate worker ports.

## Checks in one process

1. The main thread checks zero-size allocation, frees the result and passes a different 37-byte buffer to each of two workers.
2. Both workers must reach the start barrier. Each grows its assigned buffer past a page boundary using typed reallocation, verifies the original bytes and writes the final byte. A deliberately oversized ordinary reallocation must fail while the old data stays live.
3. Each worker shrinks its buffer to 17 bytes, checks the prefix and returns ownership to the main thread. A separate oversized `reallocf` must release its original allocation. Each worker observes two allocation failures. The main thread retains its own error value.
4. Workers check their stack boundaries and clear their own QoS slots. A barrier prevents either stack from being recycled while another worker can still allocate. XNU terminates the workers and the main thread checks that all ten stack pages are unmapped. The main thread frees the returned allocations through Apple's typed wrapper.
5. The process checks nine successful allocations and nine frees across all threads. After client execution it rechecks the main thread's TSD, callback table and Mach ports.

The first ARM64 runs stopped at the cleanup check. An earlier worker could exit before the other had finished allocating, so a former stack address could be reused. The final test separates the allocation and termination phases. It also distinguishes a worker timeout from either worker's stack check.

## Scope and reproduction

This tests Apple wrapper dispatch into a limited project allocator and project thread startup on XNU. The test does not initialize the prebuilt iOS libmalloc or libpthread, implement a complete pthread object or invoke cache code. The two emulators use [QEMU virt profiles](../../../../../paired-qemu.md) with one virtual CPU each.

Run from the repository root with the existing local lab.

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --callbacks
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --callbacks
```

The paired `--startup` runner includes this case. Inventory, hashes, boot reports and logs stay in the private lab under `storage-lab/pac-kernel/apple-callbacks`.
