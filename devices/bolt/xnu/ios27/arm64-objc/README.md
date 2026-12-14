# Objective-C messages across images on the Razer kernel in QEMU

The [Test 11 kernel](../../usb-log/test11.md) runs an [ARM64 Objective-C app](client.m) that imports two classes, `objc_msgSend` and a test function from a project library. The application and interpreter stay identical across six RAM disks. Only the class library changes. Each guest also runs the three archived C clients from Test 11 and checks their original exit codes of 71, 95 and 42.

## Startup

1. XNU starts the application's [project interpreter](../../usb-log/multi/linker.c). The optional class library support is enabled only for this experiment. The host checks the Mach-O layout and records the size and CRC of each expected library.
2. The [library reader](class_image.h) maps the file privately. The [guest decoder](rebases.h) reads the classic pointer relocation stream emitted by LLVM. The supported operations set a segment and offset, move the cursor, and adjust runs of pointers with or without gaps. See the [Mach-O opcode definitions](https://github.com/apple-oss-distributions/xnu/blob/main/EXTERNAL_HEADERS/mach-o/loader.h) and [Apple's description in code](https://github.com/apple-oss-distributions/dyld/blob/main/common/MachOAnalyzer.cpp). The Mac supplies a count and an ordered checksum for comparison. The guest discovers each location from the file.
3. The loader seals the class lists and initializer pointer read-only and enables execution on the text pages. The [app binding code](messages.h) reads one six-slot `DYLD_CHAINED_PTR_64` chain. It resolves the two functions and two class objects by following shared prefixes in the library's export trie. It maps the app's `probe:` and `bias:` references to the library's existing selector strings so the runtime can compare identities by pointer. All six bindings must validate before the first write.
4. The library constructor registers the two classes. It requests the child first and visits both again. The [project runtime](../dynprobe/class_runtime.c) requires exactly one parent load followed by one child load before main.
5. The [ARC code](../dynprobe/pools.m) lends the app two instances through a synchronous callback while both pools are active. The app reads, changes and restores the child value through inherited methods. After the child is freed the callback receives the live parent and a null child, and verifies that a message to nil returns zero. The app compares the child class method result with its earlier instance result and the library's own result.

## Verified results

All six cases returned the expected exit code on both QEMU max and Cortex-A55. All 12 guests reached the shell. The app, interpreter and five libraries rebuilt byte for byte. Building without the class library option still produced the archived Test 11 interpreter.

| Library | Exit code | Evidence |
| --- | ---: | --- |
| Original | 57 | Child override returns 5 and both pools drain |
| Changed override | 59 | Same executable calls the replacement method and gets 7 |
| Extra owner | 57 | The child survives its inner pool until its owner is cleared |
| Early return | 150 | Both scopes unwind and both objects are freed |
| Invalid class startup | 133 | The child reports invalid state and main never starts |
| Absent | 111 | The dependency is missing and no class runs |

The [host checker](controls.py) compares the kernel, programs, libraries and serial reports with the expected inputs and outcomes. It verifies nine compiled call sites to the message stub. For each library it checks all 47 relocated pointers and compares the [six resolved app pointers](verify_messages.c) with the host tools. Across five libraries it rejected 10 invalid relocation streams and 40 incorrect bindings. The log checks rejected 318 altered reports.

The first build emitted a table of absolute pointers in the interpreter and the guest reported `EXC_CORPSE_NOTIFY` before main. The project interpreter cannot relocate itself. The names now live inline, the build checks for interpreter fixups and the serial checker rejects that exception even if the child status appears to be zero.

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

The private results directory is `storage-lab/pac-kernel/messages-arm64` under the lab. It holds `summary.log`, the per-CPU serial logs, generated files and six QEMU packages. No phone image is created.
