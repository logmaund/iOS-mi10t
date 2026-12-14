# Reading original iOS 27 service configurations

On December 14, 2026, both Apollo and Bolt parsed every job in the original iPhone13,1 build 24A446 launch catalog, plus all 659 labeled files from the main LaunchDaemons directory. Each profile passed four boots using the [paired runner](../../../../paired-qemu.md). The [earlier comparison](../compat/README.md) remains a regression test for the project's two fixture managers.

| Guest observation | Catalog | Standalone files |
| --- | ---: | ---: |
| Jobs parsed per boot | 729/729 | 659/659 |
| Mach service declarations | 2,557 | 2,415 |
| Program arguments | 652 | 592 |
| RunAtLoad explicitly true | 55 | 50 |
| Disabled expressed as a dictionary | 13 | 13 |
| KeepAlive explicitly true | 25 | 24 |
| KeepAlive expressed as a dictionary | 66 | 60 |
| Jobs with LaunchEvents | 419 | 394 |
| Ordered 64-bit checksum | 15186787457285621377 | 5872464606823963401 |

The populations overlap. A declaration count includes repeat names across jobs. The catalog lists 39 Mach services under SpringBoard, 21 under backboardd and three under runningboardd. The reader preserves all their options. The guest never starts an executable named in a configuration or publishes a service. The project's own Objective-C client still exits with 57 after the reader exits with 0.

## What enters the guest

[reference.py](reference.py) checks the private inputs against the hashes in [catalog.py](../compat/catalog.py). It frames each unchanged file with a length in a local RAM disk. The first file is the 2,475,812-byte binary System/Library/xpc/launchd.plist. The guest walks its object table directly to locate the LaunchDaemons dictionary. It expands only this section, one entry at a time. The remaining source files are 465 binary and 194 XML jobs in filename order. The unlabeled jetsam properties file is excluded.

[reader.h](reader.h) and [xml.h](xml.h) produce a common typed tree. [service.h](service.h) extracts the label, program, argument list, services, launch events, RunAtLoad, Disabled, KeepAlive and ThrottleInterval. Program takes precedence over the first argument. A missing field has a null pointer. A present false value has a boolean node. Conditional dictionaries, individual service options and unrecognized fields stay available in the tree. A caller must consume or copy the views before reusing the tree or input buffer.

This is a reader for the observed formats. It supports ordered binary object offsets and ASCII job strings. It limits each expanded tree to 2,048 nodes and a depth of 32. The XML subset handles comments, empty containers, booleans and the decimal forms present in the files. It rejects entities and unsupported markup. The guest accepts files up to 3 MiB. Arbitrary plist formats, policy evaluation, conditional predicates, event delivery and Apple process startup remain outside this test.

## Verification

Python plistlib independently decodes both sources. The Mac and guest C builds compute ordered FNV-1a checksums over the catalog paths, all nested job keys and values, and the separate fields selected by the service reader. The encoding includes types, lengths, integer or floating point bits and explicit markers for absent fields. This checks for decoding differences. SHA-256 separately pins the original files and boot artifacts.

Each run rejects 24 malformed, unsupported or over-limit cases. The offline verifier rejected 184 altered transcripts across eight boots. The archived kernel used the two profile CPU proxies and QEMU max. The experimental kernel used Cortex-A710 and max. No physical hardware was involved.

From the fork root with the private lab and extracted 24A446 system image available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/config
"$lab/.venv/bin/python" -Bu "$suite/test_config.py" "$lab"
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab"
```

The full paired suite includes this test with `--startup`. Use `--startup --verify-only` for a saved-run check. Generated inputs, images and logs stay in the private lab under `storage-lab/pac-kernel/config`.
