# SpringBoard scalar properties

The paired `--properties` workload uses the private 24A446 cache. Both guest interpreters run linked copies of individual Apple accessors on [project-owned instances](ivars.md). The SpringBoard application, its UI, the original image loader and arbitrary framework methods remain outside this test. No phone storage is involved.

## What runs

The [host reader](property_index.py) and the [guest reader](property_index.h) inspect direct instance property lists. The record contains a name and attribute string as described in [Apple's runtime structures](https://github.com/apple-oss-distributions/objc4/blob/main/runtime/objc-runtime-new.h) and [property attribute guide](https://developer.apple.com/library/archive/documentation/Cocoa/Conceptual/ObjCRuntimeGuide/Articles/ocrtPropertyIntrospection.html). The readers agree on 16,096 declarations. None of the SpringBoard classes in this input required grouped property lists.

The host selects complete two-instruction bodies and copies them into the private build's text section. The only accepted operations are a scalar load or store at the declared field offset from the receiver, followed by a return. Each requires a matching signature, exactly one eligible local method from the class image, a known ivar type and a supported default initializer. A writable property requires both methods. The linked executable and the guest independently compare the bytes to the cache. The cache mapping stays read-only and no original implementation address is called. Exported-name storage allows 1,024 entries with a separate byte bound for the symbol and string tables.

| Scalar | Read/write | Read only |
| --- | ---: | ---: |
| Boolean | 250 | 127 |
| Signed 64-bit | 75 | 69 |
| Unsigned 64-bit | 38 | 45 |
| Double | 117 | 41 |
| Total | 480 | 282 |

These 762 getters and 480 setters belong to 260 SpringBoard classes. 155 properties use a nondefault selector. The [dispatcher](libkernel/libs/properties.c) uses the selected method table and entry, preserving the distinction between identical selector names on different classes. The property reflection API exposes the supported subset. The full TSV also records 12,844 metadata-only declarations, 2,322 unsupported receivers and 168 properties needing other implementations. This workload excludes object ownership, computed properties, atomic accessors and other side effects.

## Checks

The [compiled client](libkernel/libs/property_client.m) exercises dot syntax on four properties, including an inherited `SBApplication.restoringIcon` getter named `isRestoringIcon` with backing field `_isRestoringApplicationFromHiding`. The test sends this message to an `SBWebApplication` proxy. It also checks a negative count, a high-bit unsigned count and a double passed through the floating-point ABI. The `playingAudio` setter contains additional behavior and stays unavailable.

The [guest sweep](libkernel/libs/property_lab.c) checks all selected methods with a new receiver for each property. It seeds read-only fields through the test harness. It verifies the returned bits, the stored field, neighboring bytes and class pointer. The extra 766 allocations per client must balance. Negative cases cover uninitialized receivers, a noncanonical Boolean, a read-only setter and mismatched call types.

Each boot runs two concurrent clients followed by a third. Both profiles in each pair use the same kernel and RAM disk. Counts below are client completions in QEMU.

| Interpreter | Bolt CPU | Apollo CPU | Bolt | Apollo |
| --- | --- | --- | ---: | ---: |
| ARM64 | Cortex-A55 | Cortex-A76 | 3/3 | 3/3 |
| ARM64 | max | max | 3/3 | 3/3 |
| ARM64e | Cortex-A710 | Cortex-A710 | 3/3 | 3/3 |
| ARM64e | max | max | 3/3 | 3/3 |

A second build repeated the matrix. All 48 client launches passed. Both sets of linked binaries, RAM disks, catalogs and runtime records matched. The host controls rejected nine malformed or unsupported attribute strings, 40 modified instruction pairs and 2,748 altered transcripts per build.

## Reproduction

From the fork root, use the [paired setup](../../../../paired-qemu.md) and the private inputs.

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --properties
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --properties
node "$suite/check_property_browser.js" "$lab/storage-lab/pac-kernel/apple-properties"
```

The controls generate `property-index.tsv` and an offline `property-browser.html` in the private output folder. The Node test checks search, filters and pagination with a minimal DOM. Generated catalogs, linked instructions and boot images stay outside Git.
