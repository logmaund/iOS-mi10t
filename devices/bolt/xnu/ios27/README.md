# Reading the iOS 27.0.1 system volumes under Darwin

On December 13, 2026, a separate ARM64 QEMU build of XNU read all three APFS volumes from **one emulated USB data drive** in one boot. The Razer currently runs [USB Test 11](../usb-log/test11.md). The phone's 64 MiB boot_b partition holds the small Darwin experiment. The 14,990,442,496-byte GPT image stays on the Mac.

This proves file access in the emulator. The virtual machine boots a separate EFI application and uses the project's small RAM root and init. Apple executables are opened as data only. The image is a data disk with no EFI loader. It is unsuitable for flashing to either phone.

The [combined boot and data experiment](storage/README.md) adds an EFI partition to a separate local copy. It tests the entire boot from one virtual stick and includes a read-only adapter for writable media.

See the [paired startup comparison](compat/README.md) for the guest runtime and import inventory. The [service configuration reader](config/README.md) tests the original launch catalog and daemon files on Apollo and Bolt.

The [paired cache test](cache/README.md) reads the original system cryptex, checks every cached image header and locates the SpringBoard framework export in each guest. The [runtime layout test](layout/README.md) keeps those regions at their relative offsets throughout a project client launch. The [independent launch test](layout/README.md#independent-launches) compares two live clients and a restart against the same cache files. The [libkernel test](layout/libkernel/README.md) runs Apple’s open-source Mach initialization and verifies its ports on both profiles. The [callback workload](layout/libkernel/callbacks.md) tests Apple’s allocation and thread wrappers in the same interpreters. The [early heap and thread key test](layout/libkernel/libs/README.md) runs selected Apple libmalloc and libpthread sources across client startup and teardown. The [zone and synchronization test](layout/libkernel/libs/sync.md) checks two workers exchanging allocations through Apple’s mutex and condition-variable routines. The [dispatch suite](layout/libkernel/libs/dispatch.md) tests asynchronous callbacks, groups and barriers with two pthread workers.

The [paired single-import test](single-import/README.md) checks local ARM64 dependency binding and rejection of absent and incompatible providers on both profiles.

## Measurements

The inputs match the Apollo profile for iPhone13,1, D52gAP, build 24A446. All three partition payloads matched the SHA-256 hashes of the staged images. The host also checked the protective MBR, primary and backup GPT checksums, partition identities, sizes and alignment.

| Partition | APFS volume | Bytes | Guest mount |
| --- | --- | ---: | --- |
| iosroot | Rave24A446.D52gOS | 9,472,835,584 | /mnt |
| ioscache | Rave24A446.D52gSystemCryptex | 5,498,732,544 | /cache |
| iosapp | AppCryptex | 16,777,216 | /app |

1. A baseline used copies of the archived Test 10 kernel and RAM root, a QEMU loader with virtio enabled, and one volume per boot. All ten files in [the sample list](read_volumes.py) passed.
2. A separate kernel used two virtual CPUs. Core 0 remained in the UEFI service loop. Core 1 ran XNU with the firmware block client enabled. Both three separate virtual disks and a single virtual USB disk worked. The guest used block nodes such as /dev/ufs_iosroot. Mounting the corresponding character node had failed with error 15.
3. In each combined run, all mounts reported read only. The guest compared FNV-1a hashes of ordinary reads and memory-mapped pages for eleven files. Samples included launchd, dyld, SpringBoard, Setup and a 125 MiB dyld subcache. The subcache ending in .03 also matched a separate 7zz extraction on the Mac with FNV-1a 6336421160979014760 and host SHA-256 f04a18104be960e6fc3ce5041041afb0044535b87115a8091cc6d4192ba6babc. FNV-1a is used only for detecting read discrepancies.
4. The host rejected a corrupted backup GPT and six altered success logs. A separate VM received a sparse test disk missing the app superblock. Firmware reported incomplete mask 3 and withheld all three volumes.

The firmware accepts only the three expected sizes, APFS container identifiers and superblock signatures on media reported as read-only. USB mode checks logical partition handles. Disk mode checks whole devices. The host opens the data disks read-only in QEMU, and the EFI build excludes storage write calls. The GPT attribute alone cannot enforce read-only access.

## Reproduce on the development Mac

Use the [Test 10 workspace](../usb-log/test10.md) and its archived payload, pinned HakiOS tree, Mac QEMU wrapper, Python environment and compiler tools. Run from this directory. Allow roughly 50 GiB of free space for a fresh run plus space for the kernel build. Keep all generated files outside Git. The preparation tools here are 7zz, ipsw 3.1.761, llvm-otool and the local unzbm utility built from the HakiOS lzbitmap dependency.

The manifest command may be skipped when the 24A446 metadata already exists. Fetch and stage validate existing files before reuse. The SHA-256 pin records the original local download.

```sh
umask 077
lab="$HOME/.local/share/bolt-xnu"
py="$lab/.venv/bin/python"
root="$lab/ios-inputs/24A446"
profile="../../../../.local/apollo-source-2026-12-13/UniXNU-apollo-ios27/os-profiles/ios-27.0.1-24A446/profile.toml"
"$py" -B ../usb-log/runtime/manifest.py "$profile" "$root"
"$py" -B fetch.py "$root"
"$py" -B stage.py "$root" "$lab/ios-inputs/tools/ipsw"
"$py" -B inspect_images.py "$lab"
"$py" -B read_volumes.py "$lab"
```

Build only the isolated emulator kernel and run the storage tests in order. The last command uses the EFI application from the preceding USB run. The two firmware runs share a build directory, so run them sequentially.

```sh
"$py" -B storage/kernel.py "$lab"
"$py" -B storage/disk.py "$lab"
"$py" -B storage/run.py "$lab"
"$py" -B storage/run.py "$lab" --usb
"$py" -B storage/checks.py "$lab"
```

The private inventory is in ios-inputs/24A446/inspection/inventory.json under the lab directory. The baseline logs are in ios-inputs/24A446/qemu. The combined logs are storage-lab/firmware.log, storage-lab/usb.log and storage-lab/incomplete.log. The disk builder accepts a workspace, creates a regular local file named storage-lab/ios27-readonly.img, and verifies any existing output in place.

## Remaining hardware work

The /dev/ufs_ names come from the firmware client. The experiment does not exercise a physical UFS controller. The next hardware questions are whether the Razer firmware can run the service on a separate core and whether it exposes stable read-only USB partition handles. An ordinary writable flash drive would fail the strict read-only check. The adapter has only been exercised under emulation. The previous physical USB tests saw firmware exceptions during hotplug. No external drive was prepared for this experiment.

The [userspace compatibility test](userspace/README.md) found providers for all 705 launchd imports in QEMU. Runtime support remains open. The inventory found arm64e executables with chained fixups and ten library dependencies for launchd. Test 10's small linker and C runtime have only run the project's own programs. Apple startup, shared cache loading, graphics and input still require independent validation. The Mi 10T needs its own firmware and board tests.

The [ARM64 Objective-C experiment](arm64-objc/README.md) uses chained fixups to run a project app that sends messages to classes and instances from a separate library. It checks the project’s three-class hierarchy, metaclasses and live instance identities using a minimal project implementation of `NSObject`. It binds all 23 names in the Objective-C subset of the local launchd inventory and tests five register-specific retain helpers and eight release helpers. The same QEMU guest runs the three archived dynamic C clients on the Test 11 kernel. It leaves the installed Razer build unchanged.
