# Blocks and one-time initialization on XNU

The `--blocks` test adds four asynchronous blocks to the [dispatch suite](dispatch.md) in each launch of the project interpreter. It checks that a captured receiver and a shared variable outlive their submitting stack frame. It also forces a second worker into the waiting path of `dispatch_once`.

## Paired results

On December 14, 2026 both independent builds passed all eight boots. Each boot ran two overlapping clients and a fresh third launch. The counts below combine both builds.

| Profile | ARM64 | ARM64e | Boots | Launches | Deferred messages | Once initializers |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| Bolt, Razer Phone 2 | Cortex-A55 and max | Cortex-A710 and max | 8 | 24 | 48 | 24 |
| Apollo, Mi 10T | Cortex-A76 and max | Cortex-A710 and max | 8 | 24 | 48 | 24 |

All 192 submitted heap blocks were disposed. The linked interpreters, Blocks client, closure and lifecycle objects, root images and RAM payloads matched byte for byte between builds on each architecture. All library records and profile outcomes matched. The host rejected 1,108 altered transcripts per build. Separate checks on private copies rejected changes to eight source inputs, seven generated includes and four archived object comparisons on each architecture.

## Guest checks

1. The [Objective-C client](blocks_client.m) submits two stack blocks to a serial queue. The first pauses before it touches the captures. The submitting function returns and the caller drops its ownership of the receiver. At this point only the two heap copies own it.
2. The worker gate opens. Both blocks send `add:` to the same receiver. The first must supply 41 and the second 42 through a shared `__block` counter. The [receiver](blocks_lab.h) checks the remaining ownership count on each call. The second disposal must finalize the receiver exactly once.
3. Two asynchronous blocks on distinct workers call `dispatch_once` on a shared token. The winner waits for the contender to enter the address-wait adapter before publishing its value. Each observer acquires the completed token and checks the result. Calling `dispatch_once_f` again with a callback that would abort the test verifies the completed path.
4. The test checks disposal of all four heap blocks, the retirement of 36 callbacks including the existing 32 function callbacks, empty queues, both joins and eventual reclamation of the early malloc arena.

## Code boundaries

[The build](../../apple_build.py) verifies hashes for [libclosure-96](https://github.com/apple-oss-distributions/libclosure/tree/3668b0837f47be3cc1c404fb5e360f4ff178ca13) and [libdispatch-1415.100.11](https://github.com/apple-oss-distributions/libdispatch/tree/a641558f447659d90ad002ef0ee6f0212273fbfc/src). Apple Clang emits small relative block descriptors, capture helpers and a selector-specific message call. The host verifies the client's imports, the archived objects, linked symbols and the guest transcript.

[The libclosure adapter](closure.cpp) uses the early allocator. It replaces three static callback pointer initializers with zeroed slots and calls `_Block_use_RR2` before submission. The source-built runtime handles copying, reference counting, forwarding of the shared variable and disposal. The concrete block class slots come from libclosure's standalone data file. [The dispatch adapter](blocks_adapter.h) connects Apple's continuation and once functions to the project scheduler and bounded XNU address waits. The wait adapter can observe a changed word before sleeping.

This is a single-vCPU test with manual reference counting and one project implementation of the compiler's `add:` stub. General Objective-C method lookup for these callbacks, weak and ARC captures, multicore behavior, the main queue and the application run loop remain untested. The iOS 27 cache is mapped read-only. The guest runs source-built components and a project client. SpringBoard and phone hardware are outside this test.

The [main queue test](mainqueue.md) adds ARC, weak captures, method lookup and main-thread delivery.

## Reproduction

Use the [paired lab](../../../../../../paired-qemu.md) and the [dispatch prerequisites](dispatch.md#reproduction). Put the pinned libclosure checkout in `$lab/xnu-12377-hakios-deps/libclosure`. From the local fork root run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --blocks
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --blocks
```

The paired runner includes this mode with `--startup`. The private inventory, image hashes and logs are in `$lab/storage-lab/pac-kernel/apple-blocks`.
