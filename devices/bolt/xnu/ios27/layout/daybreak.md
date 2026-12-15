# Daybreak on paired XNU guests

[Open Daybreak](../../../../../Daybreak.command) from the fork root on the development Mac. The first run builds a private guest. Later runs use the saved build. Wait for both panels to draw, then click either panel to focus it. Close the window to stop both VMs.

| Input | Action |
| --- | --- |
| Click a tile or press 1 through 4 | Open Tasks, Tally, Theme or About |
| Arrow keys | Move the selection or adjust the counter |
| Enter or Space | Open the selection, toggle a task, increment the counter or switch theme |
| Click a task, counter button or theme switch | Change that control |
| Escape, Home or click the bottom bar | Return to the launcher |
| Tab | Switch keyboard focus between panels |

Task flags, counter and theme live in guest RAM. They survive returning home and reset on each boot.

## What runs

The ARM64 build uses the same local XNU kernel and RAM disk for the Bolt Cortex-A55 and Apollo Cortex-A76 profiles. It runs the bounded 24A446 notification workload with guest services. The display owner keeps its IOSurface open after the two existing workspace frames. The [Daybreak guest](libkernel/libs/daybreak.h) draws the home screen, reads commands from the console and submits a full framebuffer swap for every action. The [local viewer](daybreak.py) reads each panel through a temporary QEMU Unix socket and translates clicks and keys to a small set of console actions. The Mac never draws the guest tiles. Each VM has its own temporary firmware files. The cache image is read-only.

Daybreak is a project launcher with simulated apps. It does not run Apple's home screen, install iOS apps, deliver live notifications or implement touchscreen and GPU drivers. Input travels over the virtual serial console. The display refreshes after an action. No phone, network connection to a guest or ESP32 is required.

## Repeatable checks

The [private inputs](../../../../paired-qemu.md) and the local Tk-enabled Python environment are required. From the fork root run

```sh
./Daybreak.command --build --check
./Daybreak.command --smoke
./Daybreak.command
```

The headless check runs both profiles through a scripted sequence and checks their startup transcripts after the guest UI exits. It compares the RGB scanlines of five states against per-profile SHA-256 values. Those are home, incremented counter, checked task, night home and About. The sequence also checks that returning to the same home selection restores identical pixels. The smoke check opens both Mac panels, sends local clicks through the actual canvas bindings, then closes the test window. Logs, panel PNGs and the CPU results stay under `~/.local/share/bolt-xnu/storage-lab/pac-kernel/daybreak`. Use `--build` after changing guest code.

## Paired results

| Profile | CPU | Guest RAM | Panel | Scripted frames | Viewer clicks |
| --- | --- | --- | --- | --- | --- |
| Razer Phone 2 | Cortex-A55 | 1,407 MiB | 1440 × 2560 | 15/15 | 5/5 |
| Mi 10T | Cortex-A76 | 4,095 MiB | 1080 × 2400 | 15/15 | 5/5 |

Both profiles returned to the guest shell after the scripted exit. The local viewer uses the baseline ARM64 build. ARM64e interactive mode and physical devices are untested.
