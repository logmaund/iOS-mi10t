# Objective-C startup in the paired interpreter

The `--objc-runtime` stage follows the [system tests](system.md). A [compiled Objective-C client](objc_client.m) now exercises the interpreter's own class lookup, allocation, message dispatch and object lifetime code on both architectures. The client runs during interpreter startup, before the separate project application resumes. The guest uses project classes. Apple's iOS 27 build 24A446 supplies the import inventory. This stage does not run Apple's Foundation, Core Foundation, libxpc or SpringBoard on the guest.

## What the guests execute

- The [runtime](objc_runtime.c) constructs a project root named `NSObject`, an accumulator, a subclass and their metaclasses in memory. It uses the existing [relative method reader](../../../dynprobe/class_lookup.h), including signed class fields on ARM64e. The class records have no static pointer initializers requiring interpreter rebasing.
- The [guest checks](objc_lab.c) cover lookup by name, selector interning from a mutable buffer, class and metaclass ancestry, inherited methods, unknown selectors and nil receivers. The two selector entry points called by Clang forward to the general send routine. The subclass doubles its argument before sending to the superclass. The inherited getter reads the resulting value.
- Four instances use the existing typed allocator. The checks cover extra indexed bytes, rejected size overflow, an inherited initializer, class-level creation, and direct invocation through a method implementation pointer.
- The [ownership code](main_objects.h) shares the queue fixture's reference and weak-slot lock. An Objective-C `@autoreleasepool` drains a temporary and clears its weak observer while an outer object stays live. A retained weak load survives another pool drain. Reassigning a weak slot protects its new value when its former referent dies. The guest checks the final allocation totals, empty pools and arena cleanup.
- The [native Mac control](../../objc_controls.m) compiles the same client against Foundation with ordinary Objective-C classes. A deallocation witness checks pool timing on the Mac. Both native and guest tests compare each of 256 calls with independent unsigned arithmetic, including wraparound. The result digest must equal `c84a0a14db8c3f25`. The Mac check is separate from the guest runs.

## Comparison with the iOS import inventory

| Measured names | Previous | Current |
| --- | ---: | ---: |
| Core Foundation out of 885 | 206 | 239 |
| libxpc out of 328 | 125 | 142 |
| Missing strong imports common to both images | 90 | 73 |

The [audit](../../frameworks.py) checks 30 functions and three data symbols. It requires the declared provider and a strong import, an interpreter definition and a reference from the guest test object. Functions also require branch targets. The verifier separately checks the compiled client's selector and pool imports. Some names already existed in a separate fixture library. The table only counts definitions in the combined interpreter.

Of the 21 previously missing shared Objective-C symbols, 17 now match. The four remaining ones concern tagged pointer registration and representation. The cumulative runtime still needs a way to register real shared-cache classes and bind callers to their original providers. These measurements give no direct percentage of SpringBoard readiness.

## Scope

The test registers three fixed project classes and admits 32 selectors of up to 63 bytes each. Dispatch handles a receiver, a selector, at most one machine-word argument and one machine-word result. Missing-method queries return null, and an actual unsupported send traps. There is no general forwarding, floating-point or aggregate calling convention, tagged object support, or dynamic image registration. The empty cache is a placeholder and dispatch walks method lists. Each test thread has room for eight pool levels and 32 pending releases. The workload exercises nested pool ownership on the main thread. It does not establish concurrent pool or weak-reference behavior for arbitrary Apple objects.

## Paired results

On December 14, 2026, two independent builds produced identical interpreter binaries, client objects, RAM disks, guest root images and measured library output. Each architecture used an identical kernel and RAM disk within its pair. Every launch matched the native arithmetic result.

| QEMU profile | Architecture | CPU | Boots passed | Client launches |
| --- | --- | --- | ---: | ---: |
| Bolt | ARM64 | Cortex-A55 | 2/2 | 6 |
| Bolt | ARM64 | max | 2/2 | 6 |
| Apollo | ARM64 | Cortex-A76 | 2/2 | 6 |
| Apollo | ARM64 | max | 2/2 | 6 |
| Bolt | ARM64e | Cortex-A710 | 2/2 | 6 |
| Bolt | ARM64e | max | 2/2 | 6 |
| Apollo | ARM64e | Cortex-A710 | 2/2 | 6 |
| Apollo | ARM64e | max | 2/2 | 6 |

The verifier rejected 246 altered symbol, import, call and reference cases per architecture and 2,244 altered transcripts per build. The previous system workload passed eight fresh regression boots. Its interpreter, root image and RAM disk matched the previous files on both architectures. No physical phone was tested.

## Reproduction

From the fork root with the [paired setup](../../../../../../paired-qemu.md) and private inputs, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --objc-runtime
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --objc-runtime
```

The paired runner includes this workload with `--startup`. The per-CPU serial logs, summary, imports and remaining shared names stay under `$lab/storage-lab/pac-kernel/apple-objc-runtime`.
