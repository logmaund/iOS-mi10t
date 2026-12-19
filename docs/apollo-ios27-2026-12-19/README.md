# Apollo iOS 27.0.1 (24A446) bring-up patches (2026-12-19)

Clean, source-only patches against `apollo-source-2026-12-13` that brought real `arm64e`-noPAC iOS 27.0.1 (24A446) + Apple kexts up through `launchd` (PID 1), full `dyld` shared-cache mapping, `FIPS_POST` (24/24 pass), writable 1 GiB volatile APFS `/private/var`, and 25 running early-boot daemons on a physical Xiaomi Mi 10T (`apollo`, SM8250, 6 GiB) via RAM-only boots (zero flash writes).

No Apple binaries, firmware blobs, keys, trust caches, disk images, device serials, or logs are included here.

## Patches

1. **`01-sm8250ufs-scoped-smmu-bypass.patch`** (`UniXNU-sm8250-common/kits/Sm8250Ufs/NativeUfs.cpp`)
   - Adds a scoped AArch64 SMMUv2 bypass fallback for UFS streams `0x0e0` and `0x4e0` when RAM-only firmware omits `UFSDxe` (`reuseUfsSmmuStream()` returns `"UFS stream has no match"`).
   - Leaves existing firmware mappings untouched (`mode == 1` stays 100% zero-write).
2. **`02-apollo-owner-cache-release-and-retry.patch`** (`UniXNU-apollo-ios27/patches/xnu-12377/apollo-owner-cache.patch`)
   - Guards `dyld_flags` updates with `#if (DEVELOPMENT || DEBUG)` so `build-fileset-release-reference.py` (`RELEASE`) builds cleanly with Xcode, cutting prelink stubbed functions from `146 -> 7` (and `0` stubs in `corecrypto`, `AMFI`, `APFS`, `IOGPUFamily`, `IOHIDFamily`, `IOStorageFamily`, and `IOSurface`).
   - Adds a bounded 5 s retry loop (50 x 100 ms `IOSleep`) around `native_sm8250_ufs_systemos_device()` in `apollo_owner_cache_prepare()` to eliminate the `disk0s35`/`disk0s36` attach race.
3. **`03-unixnu-feeds-nongit-guard.patch`** (`UniXNU/scripts/unixnu/feeds.py`)
   - Skips `git submodule` calls when running from a non-git source snapshot directory.

## Verified physical boot progression (RAM-only, `apollo`, 6 GiB)

- **Boot #1:** `arm64e`-noPAC `Darwin 25.5.0` (733,539 rewritten PAC instructions, 0 PAC faults) reached `sysctl` (`[0.413]`); stopped at unmapped `corecrypto` call (`146` stubbed functions because `RELEASE` reference was skipped).
- **Boot #2:** Re-enabled `RELEASE` reference (`stubbed 146 -> 7`); zero panics, zero stubs hit, zero PAC faults. `AppleImage4`, `AMFI`, `Sandbox`, `vnguard`, `trust_cache`, `APFS v3288.2.1`, all 8 CPUs, and `Sm8250Ufs` (scoped bypass `0x0e0`/`0x4e0`) came up cleanly.
- **Boot #3 (`sm8250-ufs=3`):** Owner-signed `OS` and `SystemOS` policies passed (`status=0`); Apple's APFS kext mounted `Rave24A446.D52gOS` (`disk2s1`) off internal UFS 3.0.
- **Boot #4 (`apollo-owner-root=1 apollo-owner-cache=1 apollo-systemos-libs=1`):** Mounted and authenticated both `OS` and `SystemOS`, launched `/sbin/launchd` (PID 1) and `dyld[1]`, and streamed 3.13 GiB of the shared cache with zero SCSI errors before `bootlog-reset=60`.
- **Boot #5 (`bootlog-reset=180`):** Mapped `dyld` shared cache system-wide (`1,216,932` verified `SystemOS` blocks), passed all 24 `FIPS_POST` tests (`Apple corecrypto Module v27.0`, including `mlkem`/`mldsa`, `3957 ms`), and ran `fsck`, `mount`, `apfs_boot_util`, `MSUEarlyBootTask`, `MobileAssetEarlyBootTask`, `cc_fips_test`, `keybagd`, `usermanagerd`, and `dirs_cleaner`. Stopped on missing writable `/private/var`.
- **Boot #6 (`apollo-ram-data=1 apollo-lite=1`):** Caught the 39 ms `SystemOS` attach race (`apollo_owner_cache_prepare()` fixed in patch `02`).
- **Boot #7 (`apollo-ram-data=1 apollo-lite=1` + patch `02`):** Mounted writable 1 GiB volatile APFS `/private/var`, `lite launch policy result=0`, `lite activation dirs result=0`, zero panics across 25 real `arm64e` iOS 27.0.1 processes (`launchd_cache_loader[24]`, `init_exclavekit[25]`), running cleanly to `bootlog: timed reset` at `180 s`.

## Next step

Bump `bootlog-reset=180` to `420` (7 min) so `launchd` finishes the boot task queue and starts `backboardd` / `SpringBoard` / Setup.
