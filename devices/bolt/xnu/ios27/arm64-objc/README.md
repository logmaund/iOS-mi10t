# Dynamic Objective-C startup on the Razer kernel in QEMU

The [Test 11 kernel](../../usb-log/test11.md) runs a small ARM64 application whose sole import comes from a project Objective-C library. The application and interpreter stay identical across six RAM disks. Only the class library changes. Each guest also runs the three archived C clients from Test 11 and checks their original exit codes of 71, 95 and 42.

## Startup

1. XNU starts the application's [project interpreter](../../usb-log/multi/linker.c). The optional class library support is enabled only for this experiment. The host checks the Mach-O layout and records the size and CRC of each expected library.
2. The [library reader](class_image.h) maps the file privately. The [guest decoder](rebases.h) reads the classic pointer relocation stream emitted by LLVM. The supported operations set a segment and offset, move the cursor, and adjust runs of pointers with or without gaps. See the [Mach-O opcode definitions](https://github.com/apple-oss-distributions/xnu/blob/main/EXTERNAL_HEADERS/mach-o/loader.h) and [Apple's description in code](https://github.com/apple-oss-distributions/dyld/blob/main/common/MachOAnalyzer.cpp). The Mac supplies a count and an ordered checksum for comparison. The guest discovers each location from the file.
3. The loader marks the class lists and initializer pointer read-only, enables execution on the text pages and resolves the application's import. The library constructor registers the two classes. It requests the child first and visits both again. The [project runtime](../dynprobe/class_runtime.c) requires exactly one parent load followed by one child load before [main](client.c).
4. The app calls the library's exported function. Compiled Objective-C methods exercise inheritance, overrides and superclass dispatch. The [ARC client](../dynprobe/pools.m) checks two allocated objects, nested autorelease pools, weak references and destruction order.

## Verified results

All six cases returned the expected exit code on both QEMU max and Cortex-A55. All 12 guests reached the shell. The decoder agreed with both host tools on 47 locations in each of five libraries. The checker rejected 10 invalid relocation streams and 286 changed serial reports. The app, interpreter and five libraries rebuilt byte for byte. Building without the class library option still produced the archived Test 11 interpreter.

| Library | Exit code | Evidence |
| --- | ---: | --- |
| Original | 57 | Child override returns 5 and both pools drain |
| Changed override | 59 | Same executable calls the replacement method and gets 7 |
| Extra owner | 57 | The child survives its inner pool until its owner is cleared |
| Early return | 150 | Both scopes unwind and both objects are freed |
| Invalid class startup | 133 | The child reports invalid state and main never starts |
| Absent | 111 | The dependency is missing and no class runs |

The [host checker](controls.py) verifies the kernel, programs, libraries and serial reports. It also compiles the same decoder on the Mac. For each library it compares every modified location with the independent results from LLVM and dyld_info, and checks that the amount added to every pointer equals the mapping base.

## Scope for iOS userland

This is a project ARM64 executable and library on one emulated CPU. The runtime handles only the two project classes and the method signatures exercised here. The loader recognizes just the tested files and pointer operations. The CRC checks identify accidental changes.

The [local launchd inventory](../userspace/README.md) records 23 Objective-C imports and 70 non-lazy class entries. Five names in this test library match that import list, including the empty cache symbol. Name overlap does not measure runtime compatibility. The iOS ARM64e binaries, their chained fixups, Apple's dynamic linker and the shared cache are outside this test. No Apple userland executable ran. The phone remains on Test 11.

## Run on the development Mac

Use the archived Test 10 and 11 directories, the existing iOS inventory and the local HakiOS, LLVM and QEMU tools. From this directory run

```sh
umask 077
lab="$HOME/.local/share/bolt-xnu"
py="$lab/.venv/bin/python"
"$py" -Bu test_classes.py "$lab"
"$py" -B controls.py "$lab"
```

The private results directory is `storage-lab/pac-kernel/objc-arm64` under the lab. It holds `summary.log`, the per-CPU serial logs, generated files and six QEMU packages. No phone image is created.
