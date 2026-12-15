# Local development fork

The **Mi 10T** is the primary device. The **Razer Phone 2** is a test device for shared components. See [device profiles, checks and hardware status](devices/README.md). Run `python3 -B tools/check.py` for both offline profiles. The [paired QEMU guide](devices/paired-qemu.md) covers the default emulator suite and comparison results.

Open [Daybreak.command](Daybreak.command) for the paired local emulator UI. The [Daybreak guide](devices/bolt/xnu/ios27/layout/daybreak.md) covers input, simulated apps and launch checks.

The original project description and its author's handset results follow.

---

# Darwin on Xiaomi Mi 10T (Apollo)

**iOS 27.0.1 (24A446) reaches a readable Setup Assistant on the Xiaomi Mi 10T.** On the 6 GiB Apollo handset, the clock advanced and the animated Hello text changed languages during a temporary RAM boot. Later runs still showed a spinner or a frozen frame. Touch has passed host simulation and still needs hardware bring-up. We are continuing the port on UniXNU.

The port uses the iPhone13,1 (iPhone 12 mini) userspace profile on the Snapdragon 865 / SM8250 hardware. Metal through Turnip has exercised the A650 GPU and presented frames on the handset. The current work is isolating intermittent GPU loss, making display recovery reliable, measuring time to the first usable screen, and connecting the touchscreen.

- [Bring-up results, source patches, tests and open issues](docs/apollo-progress-2026-12-13.md)
- [iOS 27 profile and upstream pins](os-profiles/ios-27/README.md)
- [Hardware bring-up checklist](docs/bring-up.md)
- [Source references](docs/reference-review.md)
- [Third-party notices](NOTICE.md)

## Source workspace

The upstream device baseline is the `ios27` branch of [Pistachio-Project/UniXNU-apollo](https://github.com/Pistachio-Project/UniXNU-apollo) at `9a3b8b7b53b0fa8d859e40ccd92297f3fadc5b76`. Keep `UniXNU`, `UniXNU-apollo`, `UniXNU-sm8250-common`, and `uefi-apollo` as sibling checkouts and follow the pinned device build instructions. The board file in this repository is the earlier reference. The tested 6 GiB changes are in the [board adaptation patch](docs/apollo-6gb.patch).

## Credits

Thanks to [enesuzun2002](https://github.com/enesuzun2002), creator of UniXNU-apollo, and [mateusseiboth](https://github.com/mateusseiboth), creator of darwin-lisa. This work builds on their projects and on the UniXNU and Pistachio-Project contributors. Codex and Gemini in Antigravity assisted with implementation, testing, and documentation.

## Collaborator source backup

[Download the working source and read the setup notes](docs/apollo-source-backup.md).
