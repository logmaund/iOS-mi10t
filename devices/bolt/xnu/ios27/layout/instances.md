# Creating Objective-C proxy instances on Bolt and Apollo

The paired `--instances` workload extends [method selection](lookup.md) using the private iOS 27 build 24A446 cache. A [compiled Objective-C client](libkernel/libs/instance_client.m) receives a project class proxy, sends `[[cls alloc] init]` and `[cls new]`, checks identity and ownership, and drains its pool. The loader checks the client's imports, including seven selector entry points and three register-specific ownership calls. Those calls reach the [project dispatcher](libkernel/libs/cache_dispatch.c) and the existing reference-counting code.

## What can run

The [instance adapters](libkernel/libs/instances.c) add 12 callable selector names to the previous nine.

| Operation | New sends |
| --- | --- |
| Creation | `+alloc`, `+allocWithZone:` with a null zone, `+new`, `-init` |
| Ownership | `-retain`, `-release`, `-autorelease`, `-retainCount` |
| Identity | `-hash`, `-isEqual:`, `-isMemberOfClass:`, `-isProxy` |

The adapters accept only the expected NSObject method side, image, selector and type encoding. Identity and hashing use project object addresses. Class setup follows [Apple's superclass-first initialization order](https://developer.apple.com/documentation/objectivec/nsobject-swift.class/initialize%28%29). This model records the inherited NSObject setup once per class at allocation, under a lock. It does not run arbitrary `+initialize` callbacks or model reentrant first-message initialization.

For eligibility the guest checks `+initialize` throughout the ancestor chain and checks the winners for `+alloc`, `+new`, `-init`, `-retain`, `-release` and `-autorelease`. Unsupported overrides stay visible as metadata. The same SpringBoard dependency model as the lookup workload determines eligible images.

| Class sweep per client | Count |
| --- | ---: |
| Classes inspected | 3,050 |
| Proxy objects initialized and released | 1,266 |
| Of those, classes defined in SpringBoard | 1,166 |
| Kept as metadata only | 1,784 |
| Created layouts needing alignment padding | 156 |
| Total raw instance bytes | 108,300 |
| Total aligned instance bytes | 109,312 |

The first unsupported operations were `-init` for 918 classes, `+initialize` for 821, `+new` for 23, `-retain` for 13 and `+alloc` for nine. For example, the two NSObject construction paths work for a proxy named `SBIconController`. A proxy for `SBIconView` cannot use the UIView class initializer.

## Layout and lifetime checks

The guest uses the instance size from the class record, with the [runtime's word alignment](https://github.com/apple-oss-distributions/objc4/blob/main/runtime/objc-runtime-new.h) before indexed bytes. A separate 32-slot ownership table leaves the entire instance area after the first pointer available for data. Each allocation is capped at 1 MiB. The raw size and acceptance decision for every key contribute to digest `9445338868965659501`.

The [guest cases](libkernel/libs/instance_lab.c) test zero fill, tagged and ordinary object coexistence, both construction paths, one-time setup, and preservation of 368 instance bytes and 19 indexed bytes across sends to the 376-byte icon controller proxy. The 17-byte `SBPearlInterlockObserver` record gets its indexed bytes at offset 24. The tests also cover two weak slots, a weak promotion across pool drainage, a consuming nil initializer injected on a single object, unsupported zones, arithmetic overflow, slot exhaustion and recycling.

The preexisting callback check still requires 14 allocations and matching frees before the proxy stage. The final check adds 1,266 catalog objects, four compiled-client objects, three explicit objects, 32 simultaneous allocations and one allocation returned immediately when the table is full. All 1,320 allocations must have matching frees, and the allocator must be empty after thread cleanup.

The guest creates **project-owned objects** with project implementations. It never calls an implementation pointer in the cache. It does not construct Apple framework state, invoke custom destructors or create a working SpringBoard singleton. An accepted layout measures coverage of these lifecycle operations only.

## Paired results

Each pair shares one kernel and RAM disk. Each boot runs two concurrent clients followed by a fresh third client. This is emulator coverage only.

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

The [Mac reference](instance_model.py) computes eligibility independently, reconstructs it from the TSV catalogs and checks 49 synthetic variations in method side, selector, ABI, image and inheritance. The prior lookup workload has separate regression coverage.

## Reproduction

From the fork root with the [paired setup](../../../../paired-qemu.md) and private inputs, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --instances
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --instances
```

The paired runner includes this stage with `--startup`. Results stay under `$lab/storage-lab/pac-kernel/apple-instances`. Open `instance-index.tsv` for per-class eligibility, raw and aligned sizes, and the first unsupported operation. Use `lookup-browser.html` to examine a method's source and inheritance.
