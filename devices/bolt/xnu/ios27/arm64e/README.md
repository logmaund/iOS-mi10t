# ARM64e execution under the archived XNU kernel

On December 13, 2026 a self-contained, project-built ARM64e Mach-O program executed four indirect calls and returned its expected result under QEMU. Both virtual CPUs ran the same EFI file and Test 10 kernel. The application used a static entry point, so this experiment leaves the guest dynamic loader and the Apple restore archive out of the execution path. No device was connected or written by these tests.

## Results

| Environment | ARM64 result | ARM64e result | Pointer representations for ARM64e |
| --- | --- | --- | --- |
| QEMU max, Test 10 kernel | 65 | 66 | Identical |
| QEMU Cortex-A55, Test 10 kernel | 65 | 66 | Identical, with HakiOS instruction emulation logged |
| Apple Silicon Mac, native macOS | 65 | 67 | Distinct |

The exit codes are intentional. The program returns 65 when ordinary ARM64 callbacks work. For ARM64e, 66 means the calls worked with identical representations and 67 means they worked with different representations. Other outcomes fail the test. These checks do not establish the Razer’s hardware capabilities.

The [shared callback code](callbacks.h) assigns the same function at runtime to three slots with different [Clang pointer authentication qualifiers](https://clang.llvm.org/docs/PointerAuthentication.html). It compares their bytes and calls each callback, plus an ordinary function pointer. No pointer values are logged. The guest and host use the same source. A compiler listing check requires runtime signing, authenticated calls and an authenticated return in the ARM64e fixture. Comparing the stored representations provides limited evidence about signing. It cannot establish full authentication support.

The Cortex-A55 guest logged HakiOS emulation. The max guest did not produce distinct representations even though the [earlier virtual CPU feature test](../chains/README.md) reported address authentication capability. The guest results demonstrate code execution without evidence of distinct signatures. The standalone binaries contain LC_UNIXTHREAD and have no dependency on dyld or libSystem.

## Dynamic comparison on the Mac

[native.py](native.py) also builds a separate pair of macOS applications with the two [test libraries](../chains/README.md). The system loader ran both applications. The plain ARM64 build used format 6 and the ARM64e build used format 12, including three authenticated binds and one authenticated rebase. Each program returned 57, then 61 when one library changed while the executable stayed byte-identical. These results apply only to the Mac system loader.

The experimental guest loader still handles only the plain ARM64 format 2 fixture. Nothing in this experiment runs iOS launchd, loads its shared libraries for execution, or changes the Razer. The main open question is how to support authenticated dynamic loading in a guest that actually implements pointer authentication. The successful static run alone cannot answer that.

The [address-diversity comparison](../authlink/README.md) checks function and data pointers under this kernel and tests 205 signing configurations with a native Mac application.

## Reproduce on the Mac

Use the [Test 10 workspace](../../usb-log/test10.md). The guest build uses the lab Clang, the Apple static linker, and iOS 16.5 as a compiler deployment target. The upstream freestanding RAM root builder emits macOS sysroot warnings. Both boot logs must show successful program output and a return to the shell. The native comparison requires an Apple Silicon Mac that accepts locally built ARM64e programs.

```sh
umask 077
lab="$HOME/.local/share/bolt-xnu"
py="$lab/.venv/bin/python"
"$py" -Bu run.py "$lab"
"$py" -Bu controls.py "$lab"
"$py" -Bu native.py "$lab"
```

The scripts work under storage-lab/arm64e in the private lab. The key outputs are max.log, cortex-a55.log, summary.log, native.log and arm64e-mac-fixups.txt. The guest validator rejects 13 changed logs covering missing output, unexpected callback behavior, exit codes, kernel panic and absent emulation evidence. The run uses a QEMU-only package and verifies the original Test 10 archive first.
