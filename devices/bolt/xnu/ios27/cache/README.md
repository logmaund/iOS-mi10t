# iOS 27.0.1 shared cache on Apollo and Bolt

On December 14, 2026, each profile passed four boots against the original iPhone13,1 build 24A446 system cryptex. The guest opened the ARM64e cache as private read-only data, checked the SpringBoard framework's direct export of `_SBSystemAppMain`, released every view and returned to the Darwin shell. No Apple code ran.

| Measured per boot | Apollo | Bolt |
| --- | ---: | ---: |
| Boots with archived and experimental kernels | 4/4 | 4/4 |
| Cache files including the main index | 78 | 78 |
| Concurrent mappings and successful unmaps | 103/103 | 103/103 |
| Mapped bytes | 5,934,891,008 | 5,934,891,008 |
| Sampled 16 KiB pages matching file reads | 283 | 283 |
| Image headers and load commands checked | 4,684 | 4,684 |
| Images reachable from the launcher's dependencies | 1,856 | 1,856 |
| Unresolved non-weak library references in that walk | 0 | 0 |

The [paired runner](../../../../paired-qemu.md) uses the same kernel and RAM disk for each pair. The archived kernel ran with the individual ARM64 CPU proxies and QEMU max. The experimental kernel ran on Cortex-A710 and max. Both used the same freestanding ARM64 inspection program. An ARM64e kernel boot here still runs that ARM64 reader.

## How to interpret the test

The [Mac reader](inventory.py) checks the SHA-256 of the APFS image and the SpringBoard launcher. The launcher's load commands list SpringBoard.framework, Foundation, libobjc and libSystem. Its chained import table has a single name. The guest receives these four paths and the name. It derives the rest of the results from the mounted volume. Only local project code and the small lookup list enter the RAM root.

The 5,498,732,544-byte APFS image is attached read-only through virtio. The guest mounts it read-only on /mnt. [cache.c](cache.c) reuses the [existing mapper](../userspace/resolver.c) to verify the cache and subcache identities, read the region table and request private, demand-paged views. The 5.53 GiB is virtual address space. The mappings have independent addresses and are local to the probe process. The test does not install a system-wide dyld shared region, request executable pages, apply slides or initialize libraries.

The Mac reads independently from previously extracted cache components. Both readers check the index and compare ordered FNV-1a checksums over the following inputs.

| Input | Checksum |
| --- | ---: |
| Region metadata and first, middle and last distinct pages | 355335801797105856 |
| Image names plus 24,951,096 bytes of Mach-O headers and load commands | 1339307039899376687 |
| SpringBoard framework export trie | 7689338930447481820 |
| Breadth-first dependency order | 8113116327040615403 |

The framework declares 251 regular and seven weak dependencies. Across the full traversal there are 44,158 library references including re-exports, weak and upward links. The 21 absent references cover 13 distinct weak library names. This is a static graph, so it can include optional code and omit future dynamic loads. Locating a library by name leaves its symbols, ABI, initialization and runtime services to be verified. Sampling covers only part of each mapped region.

## Milestone estimate

For a first verified call into SpringBoard's framework in QEMU, the original cache probe covered the first two of eight broad milestones. The [runtime layout experiment](../layout/README.md) adds partial evidence for the next four. This is an informal checklist. The remaining tasks may take much more effort than the first two.

1. Done. Boot XNU and run project processes, including [separate ARM64e test programs](../dynprobe/README.md).
2. Done. Locate the actual cache images, dependencies and target export in both guests.
3. The project linkers preserve relative placement across fork and match shared file mappings across [three independent launches](../layout/README.md#independent-launches). Kernel-managed shared-region support remains open.
4. The ARM64e project interpreter hands off to a client with three test libraries. Apple loader compatibility remains open.
5. Handle the necessary relocations, authenticated references and bindings at runtime.
6. The [libkernel startup test](../layout/libkernel/README.md) verifies Apple’s source-built Mach initialization. The remaining libSystem startup work and Apple class registration are open.
7. Supply the process startup environment and kernel or service contracts needed to reach the target.
8. Observe actual control entering the framework and capture an unambiguous execution trace.

A usable home screen on either physical phone has additional unknowns in CPU compatibility, storage, graphics, input, event delivery and service behavior. A headless call would not demonstrate a rendered frame.

## Reproduce

Use the private lab with the [staged volumes](../README.md), [extracted cache and ipsw index](../userspace/README.md), 7zz and paired kernel builds. Run from the fork root.

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/cache
"$lab/.venv/bin/python" -Bu "$suite/test_cache.py" "$lab"
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab"
```

The [full suite](../../../../paired-qemu.md) includes these boots with `--startup`. The verifier checks the disk identity, embedded kernel, RAM disk, guest probe, per-profile EFI hashes, expected transcripts and altered-log controls. Private results live in `storage-lab/pac-kernel/cache` under the lab. See `summary.log` for the per-CPU outcomes and `reference.json` for the Mac's dependency inventory.
