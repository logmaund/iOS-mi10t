# Which parts of libxpc and Core Foundation can the project supply?

The iOS 27 build 24A446 SpringBoard framework directly loads Core Foundation. In this cache, 103 Core Foundation imports go through libSystem to libxpc. The project's [asynchronous RPC test](libkernel/libs/rpc.md) can already carry a dictionary across a Mach port. That test uses its own message format, object lifetimes and event loop. Neither interpreter defines the 103 Apple XPC names.

The follow-up [Mach channel test](libkernel/libs/mach_channel.md) adds 16 libxpc name matches and tests service calls, barriers, reply handoff and cancellation. The table below remains the baseline for `--frameworks`.

## What the interpreters measured

The table counts undefined symbol entries in the two cached images. Every entry resolves to a provider in the Apple cache. Both project interpreters give the same name comparison.

| Image | Dependencies | Strong imports | Weak imports | Same name in dyld | Strong names absent from dyld |
| --- | ---: | ---: | ---: | ---: | ---: |
| libxpc | 20 | 326 | 2 | 29 | 297 |
| Core Foundation | 5 | 885 | 0 | 50 | 835 |

Both weak libxpc names are absent. The ARM64 Objective-C fixture supplies 10 additional names for libxpc and 13 for Core Foundation, including the message send entry. The ARM64e fixture supplies no additional names. A matching symbol may have different calling conventions, visibility, ownership or behavior. A missing name may correspond to functionality already available through a project wrapper. These counts cannot measure the share of SpringBoard that runs or establish which functions execute before its first instruction.

## Where to start

* **Mach delivery.** Of 97 libxpc imports from libdispatch, 89 strong names and one weak name are absent from the interpreter. The 16 missing strong names beginning with `_dispatch_mach_` include connection setup, reply delivery, barriers and cancellation. A useful next test would connect an existing service, exchange a reply, then cancel with a reply pending and check that each message and port right is released exactly once.
* **Object startup.** The libxpc image has 29 non-lazy Objective-C class slots and no initializer offsets. Core Foundation has 11 such class slots, one category slot and one initializer offset. An empty offset table does not rule out Objective-C startup work. The test counts slots without invoking initializers or registering classes.
* **Other providers.** Core Foundation also imports 147 names from ICU and 114 from libobjc. The interpreter has zero and 21 of those names respectively. The XPC channel is one of several independent requirements.

## How the checks work

[The host reader](frameworks.py) uses the undefined range in LC_DYSYMTAB, the LC_SYMTAB entries and dependency ordinals. It follows reexports through the cache export tries. It independently runs llvm-nm on each finished project interpreter. [The guest](frameworks.h) parses the two mapped images, follows the same routes with the C resolver and reads the external definitions from its own /usr/lib/dyld. Ordered fingerprints cover the reference flags, ordinals, names, dependency modes, reexport steps and targets, startup sections and matching names. The guest never receives the expected fingerprints. This comparison is specific to the retained tables in 24A446. It does not apply fixups or execute code from the cache.

Two builds passed all eight paired boots each on December 14, 2026. Each boot ran three clients and returned to the shell. Across the two builds, Bolt and Apollo each ran 24 clients. The interpreter, RAM disk, inventory and measured log lines matched across builds for each configuration. The controls rejected 1,404 altered transcripts per build and 17 synthetic malformed or unresolved tables on the host. Both profiles use QEMU virtual peripherals.

## Reproduction

With the [paired lab](../../../../paired-qemu.md) and private cache inputs, run from the fork root

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --frameworks
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --frameworks
```

The paired runner includes this mode with `--startup`. The private output directory is `$lab/storage-lab/pac-kernel/apple-frameworks`. Each row of `imports.tsv` lists a symbol, its strength, the declared dependency, the Apple provider and the matching files in each project build. In the hops column, L denotes a whole-library reexport and S a symbol reexport. The file `reference.json` includes individual hop targets, per-provider totals and fingerprints. Only the interpreter match is measured in the guest. The separate fixture comparison runs on the Mac.
