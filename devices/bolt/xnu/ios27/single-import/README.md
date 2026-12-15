# One iOS-targeted ARM64 import on Bolt and Apollo

The [client](client.c) has one classic non-lazy pointer bind. Its Mach-O load command names `/usr/lib/libBolt.dylib`. The [library](provider.c) exports `_sample_value` and implements `3 * input + adjustment`. The archived Test 11 project loader resolves that import using the dependency ordinal, install name and export trie. The client calls the same function with 11 and 3 and returns the sum as a process status.

The same signed client bytes were packaged into both RAM roots. Both profiles ran each case on their profile core (A55 for Bolt, A76 for Apollo) and on QEMU max. Each pair shares the same kernel and root payload. The verifier checks the exact embedded inputs, profile tags, boot and shell, ordered child statuses, and rejection of the opposite case's transcript.

| Guest program | Original | Replacement |
| --- | --- | --- |
| client | 52 with adjustment 5 | 64 with adjustment 11 |
| unrelated | 117, requested export absent | 117, requested export absent |
| staged | 111, second dependency absent | 114, executable in place of a library |

The unrelated client was linked against a different library bearing the same install name. Its requested export is absent from both installed providers. A separate control names `/usr/lib/libStage.dylib`, a path that the positive client never loads. The replacement root supplies a signed [executable](wrong_kind.c) there to test file kind. Both negative controls must exit in the loader. A shell alone cannot pass.

The [build](build.sh) uses local LLVM, ARM64 iOS 16.5, classic binds and local ad hoc signatures. macOS `codesign --verify --strict` checks each fixture before packaging and on verification. This is a check of local signed files. Device trust and Apple dyld behavior remain untested. The guest kernel and loader are the SHA-256 pinned archived project binaries. The closely related [loader source](../../usb-log/multi/linker.c) also contains later class and layout extensions. The exact archived source hash is recorded in [the runner](paired_import.py). No changes to those binaries or their memory protections are needed.

This verifies the existing fixed library paths and one regular ARM64 import. General install-name search, system providers, ARM64e dependency loading and Swift registration are outside the result. Startup and pixel regressions use a separate replay of the validated `4501f22` images. Their output comes from the guest compositor.

## Reproduction

Follow the [storage policy](../../../../../../BUILD_STORAGE_POLICY.md), measure free space and reserve a fresh stage under the project lock. From this folder run the local checks below. The runner builds the fixtures when the fixtures directory is absent.

```sh
set -eu
umask 077
lab="$HOME/.local/share/bolt-xnu"
p="$lab/storage-lab/pac-kernel"
py="$lab/.venv/bin/python"
stage="$(mktemp -d "$p/paired-import.stage.XXXXXX")"
replay="$(mktemp -d "$p/apple-sb-witness-audit.stage.XXXXXX")"
"$py" -Bu paired_import.py "$lab" "$stage"
"$py" -B paired_import.py --verify "$lab" "$stage"
"$py" -Bu ../layout/swift_witness_audit.py "$lab" "$replay"
```

The first two commands are the import test and its saved-output verification. The final command independently checks both saved guest configurations and creates fresh logs and panel captures. Only promote after validating both suites and recording the manifest.

## WitnessContract runpath

The first library load in the [Swift client](../layout/WitnessClient.swift) from the Mac control is `@rpath/libWitnessContract.dylib`. Its one `LC_RPATH` is `@executable_path`. A missing name in the original loader's absolute-name list previously stopped resolution. [The paired check](runpath.py) verifies both signed Mac binaries against the saved runtime audit, reruns the Mac control and compares the dependency name, runpath and install name with the local iOS-targeted fixtures.

The opt-in `BOLT_WITNESS_RPATH` build of the [project interpreter](../../usb-log/multi/linker.c) accepts that single sibling edge in the paired RAM root. It checks the kernel's executable path in the launch stack for a direct child of `/bin`, with one argument and an empty environment. It accepts one matching runpath regardless of load-command order. Only the explicit sibling filename is used. An absent runpath, another directory or mixed dependency list fails. The existing fixed-name path, two-dependency bound, library identity, symbol binding and memory protections remain in place. There is no general search or fallback.

The signed ARM64 [C client](client.c) calls `contract_transform` twice and returns 42 for the [tripler](provider.c) in its own directory. The same signed executable returns loader status 111 with the file absent. Separately linked clients without a runpath and with an unsupported Frameworks subdirectory both return loader status 109, even with the library present. The entire previous three-program matrix runs alongside these programs. Mac signature checks verify local ad hoc signatures. These tests make no claim of device trust.

The macOS control's real Swift conformance works on macOS. The guest uses a C library with the same install name and classic ARM64 binds. The Mac binaries are never copied into the guest. A genuine iOS Swift test still needs matching iOS-targeted Swift artifacts, their actual fixup format, libSystem and Swift Core through a supported loader. This build provides none of those system libraries. The 40 separate layout captures are guest compositor output.

Reproduce from this folder after the storage preflight with the project lock held. Keep the validated `79d74a9` fixtures in `paired-import` and the Mac control in `apple-sb-runtime-audit`.

```sh
set -eu
umask 077
lab="$HOME/.local/share/bolt-xnu"
p="$lab/storage-lab/pac-kernel"
py="$lab/.venv/bin/python"
stage="$(mktemp -d "$p/paired-import-rpath.stage.XXXXXX")"
replay="$(mktemp -d "$p/apple-sb-witness-audit.stage.XXXXXX")"
"$py" -Bu runpath.py "$lab" "$stage"
"$py" -B runpath.py --verify "$lab" "$stage"
"$py" -Bu ../layout/swift_witness_audit.py "$lab" "$replay"
```

## Swift provider boundary after the sibling test

The [dependency audit](swift_dependency_audit.py) compares the actual imports of the existing signed **macOS** control with two local file inventories. It does not load either iOS provider. On this Mac the active Command Line Tools report an iPhoneOS target triple but fail while type-checking the unmodified Swift contract. The error is `unable to load standard library for target 'arm64-apple-ios16.5'`. The project's kernel SDK lacks the Swift module. Xcode terms and selection were left unchanged.

The host control has 11 Swift Core imports in the client and one in the contract. All 12 are direct exports in the read-only 24A446 Swift Core inventory. No re-export hop was found. The older Command Line Tools iPhoneOS compatibility library lacks the contract's only Swift import, `_swift_conformsToProtocol2`. The presence of a symbol in an export trie does not establish runtime compatibility. Likewise, the order of load commands does not identify which dependency fails first. Both Mach-O files explicitly list libSystem, but their reported import tables have no direct libSystem symbol to justify adding a re-export.

The guest result covers the existing C sibling control only. No iOS-targeted Swift binary reached this loader. The Swift fixture includes system dependencies beyond the single sibling edge, and its Mac build uses a different target and chained fixups. No failure of a particular Swift Core dependency in the guest has been observed. No new guest binaries were built.

For the next check the owner can review and accept Xcode's terms if they agree and select a licensed installation with an iPhoneOS SDK and Swift standard library. Alternatively, provide a legitimately built, matching iOS ARM64 client and contract library with their toolchain and deployment versions. Verify the real platform, import and fixup requirements with those artifacts before attempting a trusted guest load. Providing the SDK alone does not supply the required runtime in the guest.

With the validated controls present and storage preflight complete, run from this folder. The type check is a separate readiness check. If it fails, the two replay commands remain independent.

```sh
swiftc -typecheck -target arm64-apple-ios16.5 -module-name WitnessContract -enable-library-evolution ../layout/WitnessContract.swift
```

```sh
set -eu
umask 077
lab="$HOME/.local/share/bolt-xnu"
p="$lab/storage-lab/pac-kernel"
py="$lab/.venv/bin/python"
stage="$(mktemp -d "$p/paired-import-provider-audit.stage.XXXXXX")"
replay="$(mktemp -d "$p/apple-sb-witness-audit.stage.XXXXXX")"
"$py" -Bu swift_dependency_audit.py "$lab" "$stage"
"$py" -Bu ../layout/swift_witness_audit.py "$lab" "$replay"
```

## Actual iPhoneOS Swift image on the unchanged b84ffef loader

Use an unused stage in the same paired import history. Check the storage policy
and headroom first. The build script scopes Xcode to its own process. It uses
the existing two Swift sources verbatim, library evolution on the contract and
local ad hoc signing for the two self-authored QEMU files. The inherited print
message in WitnessClient mentions macOS. It never appeared in the guest.
Do not run the iOS binary as a macOS control.

```sh
set -eu
umask 077
lab="$HOME/.local/share/bolt-xnu"
p="$lab/storage-lab/pac-kernel"
py="$lab/.venv/bin/python"
stage="$p/paired-import-iphoneos.stage"
ui="$p/apple-sb-witness-audit.stage.iphoneos"
df -k "$p"
mkdir "$stage" "$ui"
bash build_iphoneos.sh "$stage/fixture" > "$stage/compile.log" 2>&1
"$py" -Bu iphoneos.py "$lab" "$stage" > "$stage/run.log" 2>&1
"$py" -B inspect_iphoneos.py "$lab" "$stage"
(cd ../layout && "$py" -Bu swift_witness_audit.py "$lab" "$ui" > "$ui/replay.log" 2>&1)
```

The Swift 6.3.2 driver selected the iPhoneOS 26.5 SDK (23F73) and target
arm64-apple-ios16.5. The linked files themselves report both minOS and SDK
as 16.5 in LC_BUILD_VERSION. The compiler target report and driver jobs
record the actual SDK path independently. Both images pass strict local
signature verification. This makes no claim of device trust.

The client links @rpath/libWitnessContract.dylib, libSystem.B and
libswiftCore. The sibling links both system dependencies. Four client
imports correspond to real sibling exports. The eleven client Swift Core
imports include _swift_getWitnessTable. The sibling requires
_swift_conformsToProtocol, distinct from the macOS fixture's
_swift_conformsToProtocol2. All twelve names are direct exports in the
read-only 24A446 inventory. No system library was provided to this guest.

The fresh shared RAM root contains both signed files and the exact validated
interpreter. The C controls returned 52, 117 and 111. The guest child running
/bin/witness exited 109 on both profiles and both CPU modes. This is the
expected **negative** observation in iphoneos.py. A changed outcome requires
review. The original @rpath C suite is checked from retained transcripts.
It cannot use the Swift sibling as its C fixture.

The guest reports only the application parse failure. Comparing the signed
file with ../../usb-log/multi/linker.c at the pinned revision identifies
the first mismatch statically. parse(APP) receives a fixed four-page span.
The header, __PAGEZERO and __TEXT meet its prefix constraints. Load command
2 is __DATA_CONST at file offset 32768, where parse requires __DATA. The
file also has a separate __DATA and __LINKEDIT starts at 65536. The existing
layout expects __LINKEDIT at 49152. A future ordinary loader step would need
to account for the actual segment bounds and constant-data protections.
Chained fixups, both runpaths and system providers are still untested here.
No library lookup, Swift dispatch or negative Swift control ran on this path.

The independent 4501f22 replay checks eight startup boots and 40 prior guest
compositor frames. The UIKit initialization stop is unchanged. There is no
SpringBoard-rendered frame. Retain this as diagnostic evidence only.

## Signed iPhoneOS split constant data

The paired loader's opt-in constant build accepts the five-segment prefix
of the original cd86c1a iPhoneOS client. Reuse its signed client and
contract and the b84ffef and 79d74a9 C fixtures. Run from this directory
after checking the storage policy with unused staging names.

```sh
set -eu
umask 077
lab="$HOME/.local/share/bolt-xnu"
p="$lab/storage-lab/pac-kernel"
py="$lab/.venv/bin/python"
stage="$p/paired-import-const.stage.console"
ui="$p/apple-sb-witness-audit.stage.const"
df -k "$p"
mkdir "$stage" "$ui"
bash build_runpath.sh "$lab" "$stage/constant" constant
for label in swift original replacement; do
    "$py" -Bu constant.py "$lab" "$stage" "$label"
done
"$py" -B constant.py "$lab" "$stage" --verify
(cd ../layout && "$py" -Bu swift_witness_audit.py "$lab" "$ui" > "$ui/replay.log" 2>&1)
```

For retained loader evidence use --verify with the promoted paired-import-const
directory. The historical status-109 comparison reads the exact b84ffef
parser from Git. Its retained binary and file hashes remain pinned.

The new interpreter verifies the signed client's command and section
layout, 16 KiB page boundaries, protections, SG_READ_ONLY and the length
of the backing executable using the validated launch path. The existing
four-page executable parsing span stays fixed. The following __LINKEDIT
is checked as a separately bounded metadata range of at most one page.
No bytes there are dereferenced. No additional dylib or import is admitted.

The guest reduces __DATA_CONST to read-only via mprotect and queries
its own PROC_PIDREGIONINFO for both text pages, constant data, writable
data and link edit. Only exact current r-x/r--/rw-/r-- protections permit
the diagnostic. Codes 130 through 135 identify file, layout, sealing or
console failure. Codes 140 through 149 identify region or permission
mismatches. Host transcript checks also reject missing read permission,
writable and executable constant data.

All four Swift attempts stopped with 127 at command 5,
LC_DYLD_CHAINED_FIXUPS (offset 65536, size 696). This status requires
the verified layout and an in-bounds fixup command. No supported fixup
writer exists for this image. No writes were staged or applied, classic
binds cannot target the constant page, and unsupported combinations stop
before dependency loading or entry. The C roots separately exercise the
unchanged classic bindings, replacement and rejection paths.

The independent UI replay checks the prior 4501f22 guest. Its 40 matching
frames come from the guest compositor. No guest Swift dispatch, UIKit
initialization return or SpringBoard rendering is inferred.

## ARM64 offset chains on the signed Swift client

Use fresh staging directories after the policy and volume checks. This run
reuses the two cd86c1a fixture files unmodified. The constant build remains
available for replay of b913a94. From this directory run

```sh
set -eu
umask 077
lab="$HOME/.local/share/bolt-xnu"
p="$lab/storage-lab/pac-kernel"
py="$lab/.venv/bin/python"
stage="$p/paired-import-chains.stage"
ui="$p/apple-sb-witness-audit.stage.chains"
df -k "$p"
mkdir "$stage" "$ui"
bash build_runpath.sh "$lab" "$stage/constant" chains
for label in swift original replacement; do
    "$py" -Bu constant.py "$lab" "$stage" "$label"
done
"$py" -B constant.py "$lab" "$stage" --verify
(cd ../layout && "$py" -Bu swift_witness_audit.py "$lab" "$ui" > "$ui/replay.log" 2>&1)
```

For a retained replay use --verify on paired-import-chains. Each label runs
both profile CPUs and both max configurations on a shared kernel and RAM root.
The UI replay uses the independent 4501f22 baseline.

Apple's dyld_info reports version 0, DYLD_CHAINED_IMPORT and
DYLD_CHAINED_PTR_64_OFFSET (6) for the ARM64 client and sibling. Only the
client reaches the guest decoder. Its one 16 KiB chain starts in segment 2.
The existing Objective-C binder requires format 2 with VM addresses,
contiguous slots and selector rebinding. That writer is incompatible.

The guest checks mapped segment and file bounds, the fixup header, segment
index, single start, name ranges, strong import ordinals, alignment, strides,
section membership and target offsets. It rejects unsupported encodings
before publishing any plan. The loader keeps a private plan with 16 binds
from 15 imports and two untagged rebases to Swift type descriptors. It
rechecks both read-only mappings and reports a transcript checksum over
each slot offset, library ordinal, import index and name or relative target.
chain_reference.py independently constructs the expected checksum from
dyld_info. The checksum is a comparison aid only. The fixture hashes and
strict local signature checks remain separate.

Plan e49c1548 matched on four boots. The ordinary dependency parser then
recognized the WitnessContract install name and stopped with 128 at command
16, the unrecognized /usr/lib/libSystem.B.dylib load command. There was no
file lookup for that provider. No dependency was admitted by this change.
No fixups were committed, no image pages were made writable, and neither
the Swift entry point nor the unrelated-type control executed. The guest
has no supported provider closure here. The independent compositor frames
do not show a SpringBoard render.

## Why the signed client stops at 128

Replayed 05d1e6d without rebuilding. Each Swift guest printed the same XNU
page checks and e49c1548 plan, then exited 128. In the [project interpreter](../../usb-log/multi/linker.c),
path() for this build recognizes only the two project dylibs and the one
WitnessContract sibling. Command 15 records the sibling name. Command 16
is an ordinary LC_LOAD_DYLIB for /usr/lib/libSystem.B.dylib. It matches no
entry. Only this branch reports 128, after the plan, LC_MAIN and the
sibling. parse(APP) returns false, so load(APP) never runs. The interpreter
does open the main executable for its length and the console for reporting.
It does not open a dependency, invoke a system cache resolver, or receive a
signature or permission decision about libSystem. The fixed namespace is an
intentional limit of this test loader. It remains intact.

[The source audit](system_source.py) walks the real retained APFS root
read-only and checks the hashes of each binary. Under /usr/lib it finds
only the project dyld. There is no attached shared-cache disk in these
boots. Both signed inputs independently request libSystem. Client binds use
ordinals 1 and 3, but the required load at ordinal 2 still stands.

The separate UI replay sees the original arm64e cache through its existing
read-only disk. Its [identity check](../layout/dependencies.h) checks
install names. It supplies no callable system library to this loader.
The host inventory finds 36 re-export edges on the 24A446 libSystem image
and a direct Swift Core dependency on that same install name. The SDK's
libSystem.B.tbd is a text interface. None of these is a loadable provider
in this RAM root. No executable dependency, fixup or Swift control is
reported as successful.

The independent UI test still matches UIKit's AnimationKit definition and
three protocol requirements. The missing runtime witness table prevents
claiming registration or UIView initialization. Ordinary Swift work can
continue in the existing supported macOS two-module control, but it cannot
provide the guest's table. A real guest run first needs a compatible
runtime environment that normally supplies libSystem, its dependencies and
Swift Core with the original checks intact. No such source was found here.

To reproduce from this directory after the storage check, choose unused
staging names and keep the retained baselines in place.

```sh
set -eu
umask 077
lab="$HOME/.local/share/bolt-xnu"
p="$lab/storage-lab/pac-kernel"
py="$lab/.venv/bin/python"
stage="$p/paired-import-system-audit.stage"
ui="$p/apple-sb-witness-audit.stage.libsystem"
df -k "$p"
mkdir "$stage" "$ui"
"$py" -B system_source.py "$lab" "$stage"
"$py" -Bu system_replay.py "$lab" "$stage" > "$stage/loader.log" 2>&1
(cd ../layout && "$py" -Bu swift_witness_audit.py "$lab" "$ui" > "$ui/replay.log" 2>&1)
```

## Normal launch prerequisite for the iPhoneOS client

The [offline audit](launch_audit.py) follows the existing entry path before
library resolution. Its observations are from retained images, local XNU
source and saved paired transcripts. It does not run Apple dyld.

1. The Swift root builds the project's static /sbin/launchd. Its console
   command forks and invokes execve on /bin/witness. The unmodified signed
   client's sole LC_LOAD_DYLINKER names /usr/lib/dyld.
2. The two local XNU source trees show LC_LOAD_DYLINKER feeding
   load_dylinker and the interpreter vnode lookup. The audit records those
   source locations separately from evidence of what ran. On both the
   Bolt and Apollo EFI pairs, the actual embedded root contains the
   05d1e6d project interpreter at that path. The prior logs on A55, A76
   and both max runs contain its checked plan and exit 128. This is
   already an exec launch. No additional launch command will select a
   different system provider from that root.
3. Across 261 retained storage-lab root.img files, 240 had an interpreter.
   The 40 distinct hashes matched project outputs. Five files contained
   the signed client, including duplicate packaging copies. Three project
   loader versions accounted for all five. Neither UI mode selected the
   restore interpreter, including the experimental ARM64e mode.
4. The separate 24A446 inspection file is an iOS 27 ARM64e MH_DYLINKER.
   Its LC_ID_DYLINKER names the same path. Its SHA-256 matches the
   restore inventory, and macOS codesign --verify --strict succeeded
   locally. No retained guest root selected these bytes. Local verification
   says nothing about guest authorization. No denial from Apple dyld or
   from an iOS signing service was observed.

The first missing prerequisite is a supported bootable guest environment
whose own normal exec path supplies its verified system interpreter and
matching system userland. For these inputs that requires an ARM64e-capable
environment with normal pointer authentication, matching kernel and
shared-region services, the matching system and cryptex runtime, and a
supported way to authorize the developer's test there. The existing
fixture's local ad hoc signature does not establish that authorization.
The architecture difference alone does not prove an ARM64 client would
fail in a compatible ARM64e system. No supported path for that experiment
was found in this lab. An SDK or inspection copy alone cannot provide it.

The independent Home evidence remains the [UIView initialization
checkpoint](../layout/springboard.md). The relocated UIKit prefix reached
word 39. The color store is interpreted and the later drawing reader is a
separate check. Real AnimationKit registration still requires initialized
Swift type metadata and a runtime witness. The controller path separately
lacks a real application-controller context. No further independent local
UI operation was identified that would advance actual Home construction
at these stops. There was no new Swift call, UIKit return or SpringBoard
frame in this audit.

From this directory after storage preflight, use an empty audit stage.
The root index describes the available files at audit time. Subsequent
retention can change counts.

```sh
set -eu
umask 077
lab="$HOME/.local/share/bolt-xnu"
p="$lab/storage-lab/pac-kernel"
stage="$p/paired-import-launch-audit.stage"
df -k "$p"
mkdir "$stage"
"$lab/.venv/bin/python" -B launch_audit.py "$lab" "$stage"
```
