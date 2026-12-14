# Memory and string routines shared by Core Foundation and libxpc

The `--strings` workload extends the [bootstrap workload](bootstrap.md) on both QEMU profiles. It links [freestanding C routines](byte_strings.c) into each project interpreter. The tests use ordinary guest memory, the allocator callbacks and per-thread storage. They do not start Apple's Core Foundation, libxpc or SpringBoard.

## Measured coverage

The private 24A446 comparison counts a strong import as shared when both images reference the same provider and name. The new workload checks 21 previously missing shared symbols.

| Provider | Shared calls |
| --- | --- |
| libsystem_platform | `memchr`, `memcmp`, `memcpy`, `memmove`, `strchr`, `strcmp`, `strlcat`, `strlcpy`, `strlen`, `strncmp`, `strnlen` |
| libsystem_c | `__strlcpy_chk`, `strdup`, `strerror`, `strndup`, `strnstr`, `strrchr`, `strsep`, `strtol`, `strtoll` |
| libsystem_kernel | `__error` |

Core Foundation also imports `memset`, `strncpy` and `strstr`. Only libxpc imports `strcpy` in this pair. Together these changes take Core Foundation from 158 to 182 of 885 names and libxpc from 84 to 106 of 328. Both interpreters have the same 109 missing shared strong imports, down from 130. These counts measure name overlap. The verifier separately checks branch targets, archive members and guest results.

## What the guests exercise

- The [guest test](byte_strings_lab.c) compares 16 source offsets, 16 destination offsets and 65 lengths against an independent byte pattern. The 16,640 cases include self-copies, overlapping ranges in both directions and disjoint ranges.
- A writable 16 KiB page sits between two inaccessible pages. Tests place the last character, the terminator or the end of an unterminated bounded range at its upper edge. Zero-length operations use the next page's address. The test checks high bytes, truncation, empty tokens, exact fits, padding, and search matches at the limit.
- Two duplicates use the existing allocation callbacks and are freed before the guest checks the arena. These are counted separately from the original allocation workload. The guest allocator's existing size and thread restrictions still apply.
- Signed conversion uses the C locale and 64-bit Darwin `long`. Tests check the first unconsumed byte, both integer limits, overflow, invalid bases and no-digit inputs. Two workers set different errors before a barrier and verify that neither the other worker nor the main thread overwrote them.
- The build packs local Darwin messages for error numbers 0 through 107 without embedding relocatable pointers. Unknown codes use a thread-local buffer. The text comes from the build Mac and can vary across OS releases.

## Host controls

The [Mac comparison](../../string_controls.c) compiles the same C source under private names. It compares 4,096 deterministic byte and string cases and 1,404 integer conversions with the Mac's libc. An isolated child checks that the fortified copy stops when the claimed bound exceeds the destination size. The host comparison also passed with AddressSanitizer and UndefinedBehaviorSanitizer. Those sanitizers ran on the Mac only.

## Paired results

On December 14, 2026, two builds produced identical interpreters, test objects, error tables, provider and supervisor binaries, RAM disks, root images and measured library output. Each successful boot ran three clients.

| Profile | Architecture | CPU | Boots passed | Clients |
| --- | --- | --- | ---: | ---: |
| Bolt | ARM64 | Cortex-A55 | 2/2 | 6 |
| Bolt | ARM64 | max | 2/2 | 6 |
| Apollo | ARM64 | Cortex-A76 | 2/2 | 6 |
| Apollo | ARM64 | max | 2/2 | 6 |
| Bolt | ARM64e | Cortex-A710 | 2/2 | 6 |
| Bolt | ARM64e | max | 2/2 | 6 |
| Apollo | ARM64e | Cortex-A710 | 2/2 | 6 |
| Apollo | ARM64e | max | 2/2 | 6 |

The previous bootstrap workload passed eight fresh regression boots. The verifier rejected 2,100 altered transcripts per build and detected 96 removed memory and string imports, definitions or calls per interpreter. No physical phones were tested.

## Reproduction

From the fork root with the [paired setup](../../../../../../paired-qemu.md) and private inputs available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --strings
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --strings
```

The paired runner includes this workload with `--startup`. The logs, import tables and `shared-missing-imports.tsv` stay under `$lab/storage-lab/pac-kernel/apple-strings`.
