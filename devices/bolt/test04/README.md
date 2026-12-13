# Bolt Test 04 · UniXNU boot data

This standalone ARM64 EFI application tests the exported DarwinBoot structures on the Razer Phone 2. It cannot load a kernel or access phone partitions. It keeps EFI boot services active, displays its result for 20 seconds and returns. The Mi 10T profile and its hardware addresses are absent.

## What the test covers

The build reads the pinned source archive in docs. It compiles the actual BootArgs.h, BootVideo.h, WindowSize.h and PlaceImage function from UniXNU/drivers/DarwinBoot. The firmware reads the current GOP mode. A scalar adapter passes its fields to DarwinBootVideoFromGop. No drawing or mode change is requested by the diagnostic. A short framebuffer, an unsupported pixel format and a bad stride fail validation.

The test uses DarwinBoot's default 256 MiB size with a 2 MiB aligned EfiLoaderData reservation. It chooses conventional RAM from a fresh map, checks for framebuffer overlap and verifies the grant. The allocator stays data-only. An unoccupied 8 MiB span and a synthetic virtual base stand in for a kernel. PlaceImage puts the 1,152-byte arguments before the Apple tree, with no RAM disk or other payload. Only 16 KiB is written inside the reservation. Volatile reads check the argument page and full tree twice. The program clears the staging area, frees the allocation and checks the map before printing PASS.

The upstream ADT generator consumes the Bolt host fixture. The program patches the rehearsal DRAM fields to the fresh reservation and uses the generated intc node and 32-bit timebase properties. The test seed is zeroed deliberately. This tree is unsuitable for an OS boot. No CPU or interrupt controller initialization occurs. An emulator run cannot establish phone firmware behavior.

## Reproduce locally

The build uses this Mac's sibling razer/esp32 workspace for its PlatformIO configuration, virtual disk tools and Python environment. Run from darwin-phones with Zig 0.17.1, Clang, dtc, Python 3.12+ and QEMU installed. These commands do not upload anything.

```sh
python3 -B tools/build04.py
../razer/esp32/.venv/bin/python -B tools/pack04.py
python3 -B tools/test04.py
```

The generated artifacts, SHA256SUMS and emulator logs are in out/test04. Keep DarwinBoot-LICENSE with the outputs. The USB disk includes LICENSE.TXT. The main ESP32 project and Test 03 staging directory are separate.

## Handset observation

Use the Espressif entry in Simple Init after connecting the direct adapter. The heading is RAZER UNIXNU TEST 04. Record PASS 04 or the complete STOP line. Leave the board attached until firmware returns. A release error ends the trial for that session. A PASS establishes data staging and release only.

### Installed board

The previous ESP32 application matched the saved Test 03 image before replacement. The Test 04 application at 0x10000 passed the write check and a separate flash digest comparison. The USB stack started on ESP32 boot 55. Use that baseline when interpreting the next power cycle. No Razer or Xiaomi partitions were written.
