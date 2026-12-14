# iOS 27 superclass and method tables

The paired `--methods` workload reads the local build 24A446 cache under XNU. It extends the [four-image class index](libkernel/libs/tagged.md) through all of its superclass chains. The results cover these classes and their ancestry. Classes elsewhere in the cache remain outside the catalog unless reached by a parent link.

## What the readers check

The [guest](method_index.h) and [Mac reference](method_index.py) independently visit 2,905 seed classes, then 118 distinct external parents and 27 further ancestors. The readers match class addresses to definitions in the class lists of 4,684 cache images. The 145 added classes come from 25 images. All 3,050 classes have a unique owner. Both readers check for cycles and verify that each non-root metaclass points to its parent's metaclass. The longest chain has eight edges. The ancestry digest is `8753936615264772113`.

Both readers visit instance lists on classes and class lists on metaclasses. They handle direct lists and 140 groups of relative lists. Group entries have a 16-bit image index and a signed 48-bit displacement from each entry, as in [Apple's Objective-C runtime structures](https://github.com/apple-oss-distributions/objc4/blob/main/runtime/objc-runtime-new.h). The readers locate the optimization data through the [dyld cache header](https://github.com/apple-oss-distributions/dyld/blob/main/include/mach-o/dyld_cache_format.h). The version 4 buffer boundaries, compact flags and string offsets are specific to this local cache. Other layouts require separate verification.

For each of 8,482 list visits, including 19 empty lists, the readers record the class, side, list address, image index, source image and count. Each compact entry contributes a selector, type encoding and aligned, mapped implementation address to the digest. The method digest is `2370501009117059781`. Implementation addresses are used only as data. This workload does not register cache classes, choose between competing implementations or invoke SpringBoard.

| Measurement | Count |
| --- | ---: |
| Instance entries | 89,104 |
| Class entries | 8,173 |
| Total entries | 97,277 |
| Distinct selectors | 66,361 |
| Distinct combinations of class, side and selector | 95,814 |
| Entries on the 2,723 SpringBoard classes | 53,189 |
| Entries with different class and list images | 26,375 |

The last two rows can overlap. A class can receive multiple lists from different images. The catalog preserves them separately. Which lists participate at runtime depends on the images loaded and the runtime's handling of categories.

## Paired results

Each build ran three clients per boot, two concurrently and another after their exit. Both profiles in each pair used the same guest kernel and RAM disk. Each client matched both Mac digests.

| Profile | Interpreter | QEMU CPU | First build | Second build |
| --- | --- | --- | ---: | ---: |
| Bolt | ARM64 | Cortex-A55 | 3/3 | 3/3 |
| Bolt | ARM64 | max | 3/3 | 3/3 |
| Apollo | ARM64 | Cortex-A76 | 3/3 | 3/3 |
| Apollo | ARM64 | max | 3/3 | 3/3 |
| Bolt | ARM64e | Cortex-A710 | 3/3 | 3/3 |
| Bolt | ARM64e | max | 3/3 | 3/3 |
| Apollo | ARM64e | Cortex-A710 | 3/3 | 3/3 |
| Apollo | ARM64e | max | 3/3 | 3/3 |

The two builds produced byte-identical catalogs, browser, RAM disks and client records. The Mac checks rejected 15 malformed inputs and 2,388 altered transcripts per build. The previous tagged workload also passed eight fresh boots. These are QEMU results. Neither phone was tested.

## Reproduction and local results

From the fork root with the [paired setup](../../../../paired-qemu.md) and private cache inputs, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --methods
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --methods
```

The paired runner includes this workload with `--startup`. Results stay under `$lab/storage-lab/pac-kernel/apple-methods`. Open `method-browser.html` locally to explore the 144 entries on `SBIconController`, follow the link to `NSObject`, or search across images. Try filtering to class methods and finding `sharedInstance` with type encoding `@16@0:8`.

The tab-separated files retain full image paths. Use `class-index.tsv` for the entire hierarchy, `external-parents.tsv` for the 145 added classes and `method-index.tsv` for selector names, encodings, image provenance, unslid list addresses and entry numbers. The HTML and catalogs are generated locally and stay outside the fork.
