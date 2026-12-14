# Runtime layout and project dynamic linkers

On December 14, 2026 both QEMU profiles launched project programs while holding the original iOS 27.0.1 build 24A446 shared cache at its relative virtual addresses. The cache supplied read-only metadata. The only libraries called by the test programs were built from project sources.

| Profile | ARM64 Objective-C client | ARM64e constructor client | Expected return |
| --- | --- | --- | --- |
| Razer Phone 2 (Bolt) | Cortex-A55 and max passed | Cortex-A710 and max passed | 57 in 4/4 boots |
| Mi 10T (Apollo) | Cortex-A76 and max passed | Cortex-A710 and max passed | 57 in 4/4 boots |

The [paired runner](../../../../paired-qemu.md) keeps the kernel, RAM disk and read-only virtio disk identical within each pair. The ARM64 runs use the archived Test 11 kernel. The ARM64e runs use the experimental kernel and CPU models with features beyond the phones. These are QEMU virt profiles. They do not establish hardware support.

## What runs inside the linker

1. The interpreter mounts the system cryptex read-only. [The reservation code](span.h) asks XNU for a private 6,394,691,584-byte virtual span with an additional 16 KiB guard page on each end. It checks alignment, order, sizes and bounds before placing the 103 file mappings inside the reservation. All addresses use the same displacement from the cache's lowest address. The 40 gaps and both guards retain no-access permissions.
2. The 5,934,891,008 file-backed bytes are demand paged. The interpreter repeats the [cache probe](../cache/README.md) checks on 283 sampled pages, 4,684 Mach-O headers and load commands, 1,856 reachable images and the SpringBoard export trie. The test locates `_SBSystemAppMain` as data.
3. [Dependency checks](dependencies.h) classify the known clients' library requests against the mapped index. The ARM64 client requests one local class library. The ARM64e client and its three libraries each name `/usr/lib/libSystem.B.dylib`. All four lookups must identify the same mapped image and match its install name. Four other requests point to project libraries, including the Alpha to Beta dependency. The project linker supplies all callable targets.
4. The [ARM64 client](../arm64-objc/README.md) registers three classes and runs their load methods before main. The [ARM64e client](../dynprobe/README.md) checks 10 binds and 202 rebases. Both Beta initializers run before either Alpha initializer, once each.
5. [The lifetime check](runtime.c) forks after initialization. The child checks relative addresses, headers and the export digest, releases its inherited mapping and exits. The parent waits for success, checks its view again, runs the client, checks the view once more and unmaps it. The shell observes exit 57.

This establishes inheritance through fork for these fixtures. Independent processes still need a shared-region lifetime across exec. Resolving cached library names does not establish executable bindings, initialization of Apple's libraries or entry into SpringBoard. The opt-in `PAIRED_LAYOUT` mode leaves the ordinary test builds unchanged.

## Reproduce from the repository root

Use the existing local lab with the [private inputs](../compat/README.md), both kernels and the QEMU tools installed. The first command after setup rebuilds and boots all eight cases. The second independently checks the artifacts and transcripts.

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab"
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab"
```

The lab keeps `reference.json`, `summary.log` and per-CPU serial logs under `storage-lab/pac-kernel/layout`. [The controls](controls.py) verify the private disk hash, embedded binaries, paired boot reports and ordered guest output. They rejected 220 altered transcripts across the eight boots. To recheck the full saved suite, run `"$lab/.venv/bin/python" -B tools/test-phones.py --startup --verify-only`.
