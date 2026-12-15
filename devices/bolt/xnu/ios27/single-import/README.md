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
