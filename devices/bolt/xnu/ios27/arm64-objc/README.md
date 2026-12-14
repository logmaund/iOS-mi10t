# ARM64 Objective-C ownership and class identity in QEMU

The [Test 11 kernel](../../usb-log/test11.md) runs an [ARM64 Objective-C app](client.m) that imports three classes, the root metaclass, the empty cache and 26 functions from a project library. The project implements a small `NSObject` root for this experiment. It has no Foundation dependency. The application and interpreter stay identical across six RAM disks. Only the class library changes. Each guest also runs the three archived C clients from Test 11 and checks their original exit codes of 71, 95 and 42.

## Startup

1. XNU starts the application's [project interpreter](../../usb-log/multi/linker.c). The optional class library support is enabled only for this experiment. The host checks the Mach-O layout and records the size and CRC of each expected library.
2. The [library reader](class_image.h) maps the file privately. The [guest decoder](rebases.h) reads the classic pointer relocation stream emitted by LLVM. The supported operations set a segment and offset, move the cursor, and adjust runs of pointers with or without gaps. See the [Mach-O opcode definitions](https://github.com/apple-oss-distributions/xnu/blob/main/EXTERNAL_HEADERS/mach-o/loader.h) and [Apple's description in code](https://github.com/apple-oss-distributions/dyld/blob/main/common/MachOAnalyzer.cpp). The Mac supplies a count and an ordered checksum for comparison. The guest discovers each location from the file.
3. The loader makes the class lists and initializer pointer read-only and enables execution on the text pages. The [app binding code](messages.h) follows one 36-slot `DYLD_CHAINED_PTR_64` chain. It resolves 31 imports through the library export trie, including two-byte branch offsets and names that also prefix other exports. For example, the entry for `_objc_retain` must still allow a search for `_objc_retain_x19`. It checks the imported class and metaclass addresses against the relocated class list. It maps the five selectors to the library's existing names so method lookup can compare identities by pointer. All 36 slots must validate before the first write.
4. The constructor registers `NSObject`, `BoltRoot` and `BoltChild`. The [runtime](../dynprobe/class_runtime.c) requests the child first and still requires one `+load` per class in ancestor order before main.
5. The [ARC code](../dynprobe/pools.m) lends the app two instances through a synchronous callback while both pools are active. The app reads, changes and restores the child value through inherited methods. After the child is freed the callback receives the live parent and a null child, and verifies that a message to nil returns zero. The app compares the child class method result with its earlier instance result and the library's own result.

## Class identity

The app checks that class names resolve back to their class objects, an unknown name returns nil, and superclass links follow `BoltChild → BoltRoot → NSObject → nil`. It checks the metaclass chain independently. The root metaclass points to itself through its isa field and has the root class as its superclass.

The [project introspection code](identity.h) supports class objects, their metaclasses and the two live instances in the ownership table. The app compares `[obj class]` and `[obj self]` with explicit calls to `objc_opt_class` and `objc_opt_self`. The ordinary messages invoke the compiled methods. The helpers implement the case where neither method is overridden, as described in [Apple's Objective-C runtime source](https://github.com/apple-oss-distributions/objc4/blob/main/runtime/NSObject.mm). The app checks positive and negative `isKindOfClass:` results, then repeats identity checks for a nil receiver after the child is released.

## Register-specific ownership

The [project helpers](helpers.S) accept a receiver in the register named by each symbol and pass it to the existing ownership routine. The retain helpers return the receiver in x0. See [Apple’s ARM64 retain and release helpers](https://github.com/apple-oss-distributions/objc4/blob/main/runtime/retain-release-helpers-arm64.s) for the calling convention. These project routines support nil and the two live, pool-owned instances.

| Operation | Input registers |
| --- | --- |
| Retain | x19, x20, x21, x23, x25 |
| Release | x8, x19, x20, x21, x22, x23, x24, x25 |

The [app probe](register_client.S) calls all 13 imported stubs on the parent, the child and nil for 39 calls per run that reaches the pools. It places a different live object in x0 and checks x19 through x26 after each call. It checks x0 on retain. The [ownership checks](ownership.h) verify both reference counts and operation totals after each call. Each release test gets a temporary owner first. Pool drainage then calls the x8 helper for the child and x25 for the parent, including on early return. In the extra-owner case the child survives until its last strong reference is cleared.

The app also passes the imported allocator and empty cache to the runtime, calls the ordinary retain and release functions, and invokes the parent implementation through the imported superclass dispatch stub. The loader and runtime check that the class metadata refers to the same cache.

## Verified results

All six cases returned the expected exit code in the [paired QEMU profiles](../../../../paired-qemu.md). Bolt used Cortex-A55 and max. Apollo used Cortex-A76 and max. All 24 guests reached the shell. The app, interpreter and five libraries rebuilt byte for byte. Building without the class library option still produced the archived Test 11 interpreter.

| Library | Exit code | Evidence |
| --- | ---: | --- |
| Original | 57 | Child override returns 5 and both pools drain |
| Changed override | 59 | Same executable calls the replacement method and gets 7 |
| Extra owner | 57 | The child survives its inner pool until its owner is cleared |
| Early return | 150 | Both scopes unwind and both objects are freed |
| Invalid class startup | 133 | The child reports invalid state and main never starts |
| Absent | 111 | The dependency is missing and no class runs |

The [host checker](controls.py) compares the kernel, programs, libraries and serial reports with the expected inputs and outcomes. It verifies 28 compiled call sites to the message stub. For each library it checks all 67 relocated pointers and compares the [36 resolved app pointers](verify_messages.c) with the host tools. Across five libraries it rejected 10 invalid relocation streams and 50 incorrect bindings. The log checks rejected 860 altered reports.

The host independently checks each compiled helper’s register move and branch target against the symbol names, along with the app’s 13 calls through the corresponding stubs. All 26 deliberate register or branch changes in memory failed the checks.

An earlier build emitted a table of absolute pointers in the interpreter and the guest reported `EXC_CORPSE_NOTIFY` before main. The project interpreter cannot relocate itself. The names now live inline, the build checks for interpreter fixups and the serial checker rejects that exception even if the child status appears to be zero.

## Scope for iOS userland

This is a project ARM64 executable and library on one emulated CPU. The runtime handles only the three project classes and the method signatures exercised here. The loader recognizes just the tested files and pointer operations. The CRC checks identify accidental changes.

The [local launchd inventory](../userspace/README.md) records 23 Objective-C imports and 70 non-lazy class entries. The app imports and the project dylib exports all 23 names from that Objective-C subset. The project uses one provider and a fixed three-class layout. Name coverage alone cannot establish compatibility with the iOS runtime or its providers. The iOS ARM64e binaries, their chained fixups, Apple's dynamic linker and the shared cache are outside this test. No Apple userland executable ran. The phone remains on Test 11.

## Run on the development Mac

Use the archived Test 10 and 11 directories, the existing iOS inventory and the local HakiOS, LLVM and QEMU tools. From this directory run

```sh
umask 077
lab="$HOME/.local/share/bolt-xnu"
py="$lab/.venv/bin/python"
"$py" -Bu test_classes.py "$lab"
"$py" -B controls.py "$lab"
```

The private results directory is `storage-lab/pac-kernel/paired` under the lab. It holds `summary.log`, the per-profile and per-CPU logs, six common payloads and 12 virtual loader images. No phone image is created.
