# Tagged receivers and iOS class metadata

The `--tagged` workload follows the [Objective-C client](objc_runtime.md) on both paired QEMU profiles. It exercises project code and reads the user's local iOS 27 build 24A446 shared cache. No Apple class is instantiated or sent a message. The guest does not execute SpringBoard.

## Tagged objects

The [codec](tagged.c) uses the ARM64 split representation described in Apple's [Objective-C runtime header](https://github.com/apple-oss-distributions/objc4/blob/main/runtime/objc-internal.h). The project chooses its own deterministic permutation and obfuscator. The seven basic slots carry 60 bits, and the 256 extended slots carry 52. Logical tag 7 is reserved. The upper half of the extended range has a stable encoding.

The [guest](tagged_lab.c) maps the 263 valid tags to the project's `LabImmediate` class. It checks registration conflicts, three known encodings and five payloads for each tag. Every payload goes through unsigned and signed decoding, class queries and a method send. The lifetime checks retain, autorelease, store, promote and destroy weak slots without treating encoded values as heap addresses. The allocation counts must remain unchanged. This class returns the raw payload for a test selector. It does not implement Foundation strings, dates or numbers.

The interpreter now defines the registration function and the three tagged-pointer data symbols imported by both libxpc and Core Foundation. The [verifier](../../framework_controls.py) rejects 33 altered references, imports, definitions or calls per architecture. Name matches rose from 239 to 243 of 885 for Core Foundation and from 142 to 146 of 328 for libxpc. Missing shared strong imports fell from 73 to 69. These numbers measure names in the interpreter, with no claim of complete ABI compatibility.

## Read-only class index

The [guest reader](../../cache_classes.h) walks the class lists in four mapped images. It interprets offsets using the pinned cache's [shared-cache pointer representation](https://github.com/apple-oss-distributions/dyld/blob/main/include/mach-o/fixup-chains.h). Every access uses a bounded read-only view. The reader checks the class and metaclass flags, their common name, the instance size and uniqueness of the name. An [independent Mac reader](../../cache_classes.py) computes the same digest over names, class addresses, metaclass addresses, superclass addresses and instance sizes.

| Image | Indexed classes |
| --- | ---: |
| libobjc | 5 |
| libxpc | 36 |
| Core Foundation | 141 |
| SpringBoard framework | 2,723 |
| Total | 2,905 |

The digest is `8973221273443508777`. Both readers verify the parent of `SBIconController` is the cache's `NSObject`. The guest separately confirms that `objc_getClass` cannot return the indexed SpringBoard class as a callable project class. Addresses in the catalog are unslid cache coordinates. There are 118 distinct direct parent addresses outside these images. The Mac checks for cycles among the indexed parents and labels unresolved links in the private catalog.

## Host controls

The [Mac harness](../../tagged_controls.py) compares the project's C codec with 9,731 independently calculated vectors, including random payloads with a fixed seed. It also alters five in-memory copies of record fields to check rejection of a missing metaclass, invalid flags, excessive size, mismatched name pointer and missing string terminator. It never edits the shared cache.

The 9,731 codec vectors also passed AddressSanitizer and UndefinedBehaviorSanitizer on the Mac. The sanitizers were host-only.

## Paired results

On December 14, 2026, the primary build and a fresh build using the same private file permissions produced identical interpreters, guest root images and RAM disks. An additional comparison build used a different file creation mask. It passed, but its APFS permission metadata differed. Each architecture used the same kernel and RAM disk for Bolt and Apollo within a run. The table counts all three builds.

| Profile | Architecture | CPU | Boots passed | Client launches |
| --- | --- | --- | ---: | ---: |
| Bolt | ARM64 | Cortex-A55 | 3/3 | 9 |
| Bolt | ARM64 | max | 3/3 | 9 |
| Apollo | ARM64 | Cortex-A76 | 3/3 | 9 |
| Apollo | ARM64 | max | 3/3 | 9 |
| Bolt | ARM64e | Cortex-A710 | 3/3 | 9 |
| Bolt | ARM64e | max | 3/3 | 9 |
| Apollo | ARM64e | Cortex-A710 | 3/3 | 9 |
| Apollo | ARM64e | max | 3/3 | 9 |

The verifier rejected 2,316 altered transcripts per build. The previous Objective-C workload passed eight fresh regression boots. No physical phones were tested.

## Reproduction

From the fork root with the [paired setup](../../../../../../paired-qemu.md) and private inputs, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --tagged
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --tagged
```

The paired runner includes this workload with `--startup`. The private class catalog, import comparisons, summary and per-CPU logs stay under `$lab/storage-lab/pac-kernel/apple-tagged`. Open `class-index.tsv` to search by image, class or parent name.
