# Executing ARM64 chained imports in emulated Darwin

On December 13, 2026 the archived Test 10 kernel ran two new ARM64 executables on QEMU. This experiment uses our own compiler fixtures and interpreter in a separate APFS RAM root. It does not run any program from the Apple restore archive. No phone image is generated. The Razer stays on Test 10.

## What ran

[fixture.sh](fixture.sh) uses ld64.lld to emit format 2 chains for one program linked two ways. The direct case imports from libStage and libBolt. The relay case imports both functions through libStage, which re-exports libBolt. Both include a local function pointer that must be rebased. The program compares the address of the imported function against the copy used in the library, calls the functions and returns the calculated result.

[loader.c](loader.c) supports these plain ARM64 images only. It validates the fixture layout, loads two known libraries, resolves a single regular export per library and follows declared re-exports. It validates every replacement on the single data page before committing any changes to it. Library mappings are private, with executable text and separate writable data. The [classic interpreter](../../usb-log/multi/linker.c) stays unchanged.

| Guest configuration | Direct | Relay | Meaning |
| --- | ---: | ---: | --- |
| Cortex-A76, base | 57 | 57 | Both paths agree |
| Cortex-A76, changed libBolt | 61 | 61 | Two calls use the changed implementation |
| Cortex-A76, changed libStage | 59 | 59 | The stage bonus changed |
| Cortex-A76, stage bonus 9 with normal dependency only | 59 | 119 | The indirect export is unavailable |
| Cortex-A76, missing libBolt | 111 | 111 | The required file is absent |
| Cortex-A55, base | 57 | 57 | Both paths work on this second CPU model |

These are program results or deliberate loader error codes. A crash, signal, absent completion marker or unexpected exit code fails the test. The emulator uses a fresh init and the original Test 10 kernel. All runs share the same executable code for each linkage mode. The first five variants exercise different library combinations.

## Pointer authentication

The compiler comparison in [abi.py](abi.py) uses iOS 16.5 as the deployment target. Across the application and stage library the four data pointers are ordinary ARM64 relocations (type 0) or authenticated ARM64e relocations (type 11). The latter are object files only. This version of ld64.lld cannot emit arm64e chains. The native Apple linker requires libSystem for these dynamic images, and this workspace has a Mac SDK.

A separate [macOS comparison](compare.sh) uses that SDK and the Apple linker with the same source. It emitted format 6 for plain ARM64 and format 12 for ARM64e. The latter has three authenticated binds and one authenticated rebase. The Mac binaries are only inspected. The [Apple chain definitions](https://github.com/apple-oss-distributions/dyld/blob/main/include/mach-o/fixup-chains.h) distinguish these formats. Matching the format number used by [iOS launchd and dyld](../userspace/README.md) does not establish execution compatibility. The experimental interpreter rejects other CPU subtypes and formats.

[features.py](features.py) reads architectural feature fields in a separate disposable QEMU EFI application. The Cortex-A55 model reported zeros for APA, API, APA3, GPA, GPI and GPA3. The max model reported 0, 5, 0, 0, 1, 0 respectively. These readings only establish a difference between the virtual CPUs. They do not demonstrate kernel support or measure the Razer. Field definitions are in the [ARM64 register descriptions](https://github.com/torvalds/linux/blob/master/arch/arm64/tools/sysreg). The available Android baseline and Test 10 captures lack a direct hardware feature reading.

The unresolved question for native ARM64e execution is support for authenticated pointers across processor, kernel and loader. The next hardware check would be a read-only report from the actual device. The [follow-up execution tests](../arm64e/README.md) ran static ARM64e code under XNU in QEMU and a separate dynamic format 12 example on native macOS.

## Reproduce on the development Mac

Use the [Test 10 workspace](../../usb-log/test10.md), the archived Test 10 payload, Homebrew LLVM, QEMU, macOS Command Line Tools and the existing HakiOS build tree. From this directory run sequentially.

```sh
umask 077
lab="$HOME/.local/share/bolt-xnu"
py="$lab/.venv/bin/python"
"$py" -Bu test.py "$lab"
"$py" -Bu features.py "$lab"
"$py" -Bu abi.py "$lab"
bash compare.sh "$lab"
```

The work directory is storage-lab/chains under the lab directory. The serial logs are base.log, leaf.log, stage.log, ordinary.log, missing.log and a55.log. The CPU reports are features-cortex-a55.log and features-max.log. The experiment uses the QEMU-only packaging path. It makes no device connection.
