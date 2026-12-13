# Display Test 05 · Apollo and Bolt

## Physical Razer run · December 13, 2026

The operator saw five green bars on the Razer Phone 2 panel. The program reaches that frame only after the first four frames pass their pixel checks. The ESP32 recorded all 19 EFI sectors and the PASS05 file read on boot 65. No STOP05 file read was recorded. The Mac retrieved the saved entry on boot 68 after reconnection over COM. See the [hardware record](results.json).

The combined evidence supports a pass for the 480 × 112 EFI display test. The program requests PASS05 after the final pixel comparison and a successful firmware call to restore the original patch. The operator has not separately confirmed the return to the menu. This tests the real panel through UEFI with simulated GPU events. It does not reproduce or resolve the Mi 10T GPU freeze.

## Result for the Apollo team

The Mac replay reproduced an outstanding presentation that remained pending across a change in presenter generation. In the single-request mock, 60 calls to kickSwapQueue left the old request outstanding. Injecting a failure for that request released the queue. The next validated frame took the CPU path and the replacement presenter could take a subsequent frame. A separate check modeled a reported success without a new visible frame.

This behavior protects transfer ownership. It does not establish why Apollo froze. For a stalled run, match each offered sequence to its delivery, completion or abandonment. At the first missing frame, compare the outstanding sequence and waiter generation with the time of the last visible change. If all sequences complete, investigate whether the content changed. A GPU completion counter alone cannot answer that question. Preserve ownership until the transfer has actually ended.

## Method and scope

The pinned GopFramebuffer-apollo export supplies kickSwapQueue, finishGpuSwap, halfTable, convertHalfRows and NativeHalfCodes.h. The test substitutes a one-deep transport, early retirement, synthetic colors and simulated GPU status codes. It runs no Adreno, SMMU or kernel code. The visible steps represent one initial success, three reported failures followed by two CPU frames, and two successful frames after the presenter changes. All five diagnostic images use the CPU converter regardless of the simulated path.

Host checks covered the padded Apollo 1080 × 2400 surface and the measured Bolt 1440 × 2560 geometry, in both half-float modes. Every output pixel and row pad was checked. A separate comparison against the shared threshold reference passed for all 65,536 binary16 patterns in each mode. AddressSanitizer and UndefinedBehaviorSanitizer were enabled.

The EFI build uses a 480 × 112 patch centered on the current display. It saves the underlying pixels, presents one through five bars, reads back every RGB pixel via UEFI GOP, and attempts to restore the patch. The last frame is green. Watch the panel as a separate check because firmware readback cannot prove physical refresh. The app stays in boot services.

## Mac tests

From the fork root, using the same sibling ESP32 environment as Test 04, run the following commands. They have no upload step.

```sh
python3 -B tools/display05.py
../razer/esp32/.venv/bin/python -B tools/pack05.py
python3 -B tools/test05.py
```

QEMU with the USB disk present and with it added at the shell showed all five steps in independent screen captures. Both read PASS05.TXT. A guest without graphics stopped at NoGop and read STOP05.TXT. The tests use the reconstructed read-only FAT disk from the ESP32 build. Build hashes and logs are under out/test05.

## Result reporting

The EFI program opens one of two status files on its source volume. The ESP32 saves which file sectors were requested. The Mac reads the saved flags over COM. This is one-way evidence, with no automatic menu navigation, arbitrary command execution, or phone partition writes. A missing read, both files read, or an incomplete EFI read is inconclusive. Other hosts may cache or prefetch sectors, so compare the hint with the physical screen. Keep the USB ports attached one at a time until the board power design is confirmed.
