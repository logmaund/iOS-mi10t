# Objective-C method selection and proxy dispatch

The paired `--lookup` workload uses the [iOS 27 method tables](methods.md) from the private 24A446 cache. Each XNU client builds its own lookup index from the mapped bytes. It can resolve class and instance messages, start a search at the superclass, and use the winner to choose a project implementation. The shared cache stays read-only.

## Choosing a method

The [guest index](cache_lookup.h) distinguishes class and instance tables, compares selector text on hash collisions, and keeps each class's first eligible entry in cache order. It follows the parent link only when the current table has no eligible match. For a class message the lookup follows metaclass links. Each of the six root metaclasses points back to its root class, which the guest verifies before walking the chain.

Apple's [relative-list iterator](https://github.com/apple-oss-distributions/objc4/blob/main/runtime/objc-runtime-new.h) skips unloaded images and the [runtime lookup](https://github.com/apple-oss-distributions/objc4/blob/main/runtime/objc-runtime-new.mm) returns the first matching method in the lists it searches. This test uses the 1,856 images reachable from SpringBoard's four dependencies as a **model** of the loaded set. It includes reachable weak dependencies present in the cache. Actual image loading, later category attachment, dynamic method resolution and forwarding are outside the model.

| Local table measurement | Count |
| --- | ---: |
| Method entries visited | 97,277 |
| Entries from eligible images | 90,281 |
| Distinct class, side and selector combinations | 95,814 |
| Combinations with an eligible local winner | 89,887 |
| Combinations with competing eligible entries | 351 |
| Combinations where the first entry was skipped and a later one won | 101 |

Five of the 101 skipped-first cases also have multiple eligible candidates. The TSV labels these five as first eligible, so 96 rows carry the skipped earlier label. For 38 combinations with no eligible local row, lookup succeeds higher in the hierarchy.

Each client tries every entry's selector starting at both its own table and its parent table. It also tries `class` and `description` at all 6,100 class and metaclass starting points. The [Mac reference](cache_lookup.py) uses dictionaries and checks the start key, winning key, list address and entry number in request order. All 206,754 queries contribute to digest `4088736479676735149`. There are 100,263 local hits, 14,101 inherited hits and 92,390 misses. Many super queries intentionally start above the only definition.

## Messages sent by the guests

The [bridge](libkernel/libs/cache_dispatch.c) supplies separate proxy classes through `lab_proxy_class`. This preserves the existing project class registry, including its own `NSObject`. The [dispatcher](libkernel/libs/objc_runtime.c) routes proxy receivers through the same `objc_msgSend` and `objc_msgSendSuper2` entry points as the compiled project client. The probes send messages from C to these entry points using the interpreter's word-sized calling convention.

- Normal lookup of `-[SBIconController description]` chooses SpringBoard. Starting at its superclass selects the CoreFoundation list on `NSObject` ahead of the libobjc list.
- The `NSData` selector `gzipInflate` skips SymptomEvaluator and selects SpriteKit under the test's image model.
- A proxy for `SBIconView` inherits `__isKindOfUIView` from `UIView`. A send starting above `UIView` reaches the UIKitCore category on `NSObject`. The project adapters return true and false respectively.
- Class and instance sends exercise identity, class, superclass, ancestry, selector availability and the CoreFoundation category selector `isNSObject__`. Nine distinct selector names have project adapters. The bridge checks owner, source image, selector, type encoding and applicable method side before binding.

Use `lab_table_find` to inspect a method and `lab_proxy_send` to distinguish a miss, a metadata-only match and a bound call. The latter can return a legitimate zero value. Proxy availability checks advertise only bound operations. The strict send entry points trap on unsupported sends, so callers must check availability first. Cache entries never become native function pointers. Proxy records are interpreter fixtures with no Apple object storage or lifecycle. For example, `+[SBIconController sharedInstance]` resolves to SpringBoard but has no callable adapter. No SpringBoard implementation runs.

## Verification

| Profile | Interpreter | QEMU CPU | First build | Repeat build |
| --- | --- | --- | ---: | ---: |
| Bolt | ARM64 | Cortex-A55 | 3/3 | 3/3 |
| Apollo | ARM64 | Cortex-A76 | 3/3 | 3/3 |
| Bolt | ARM64 | max | 3/3 | 3/3 |
| Apollo | ARM64 | max | 3/3 | 3/3 |
| Bolt | ARM64e | Cortex-A710 | 3/3 | 3/3 |
| Apollo | ARM64e | Cortex-A710 | 3/3 | 3/3 |
| Bolt | ARM64e | max | 3/3 | 3/3 |
| Apollo | ARM64e | max | 3/3 | 3/3 |

Each pair shares one kernel and RAM disk. The counts are client launches per boot. Each boot runs two concurrent clients and a fresh third client. The Mac checks exercise four image-selection and ordering cases, three invalid class graphs and 2,460 altered transcripts per build. The preceding `--methods` workload has eight separate regression boots. Both builds produced identical lookup digests, client records, generated catalogs and browsers. These results cover QEMU only.

## Reproduction

From the fork root with the [paired setup](../../../../paired-qemu.md) and private inputs, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --lookup
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --lookup
```

The paired runner includes this stage with `--startup`. The generated files stay under `$lab/storage-lab/pac-kernel/apple-lookup`. Open `lookup-browser.html` locally to trace a selector or compare the five examples. The browser labels skipped images and shadowed candidates. The file `lookup-index.tsv` lists normal and super results for each distinct local key. The optional command below compares all 191,628 browser traces with that table using a minimal DOM in Node.

```sh
node "$suite/check_lookup_browser.js" "$lab/storage-lab/pac-kernel/apple-lookup"
```
