# UniXNU Test 04 on the Razer Phone 2

**PASS reported on December 13, 2026.** The standalone ARM64 EFI diagnostic ran under Renegade 2301.1 on the SDM845 Razer Phone 2. The operator reported the result from the screen. The operator confirmed the return to UEFI. The staging address was not recorded.

The diagnostic used the DarwinBoot headers and placement routine from the Apollo collaborator export. The recorded UniXNU source revision was `7d85ede80092050f4d87f72ac7229bb605ce07fb`. The local test revision was `6a9da64f11837ff115e4c11c80665c23ce1f2af5`.

- DarwinBoot accepted the live GOP framebuffer parameters through the test adapter.
- UEFI granted a 256 MiB data reservation aligned to 2 MiB. The diagnostic used a 16 KiB area for the arguments and tree.
- The 1,152-byte argument structure and 12,152-byte Apple device tree passed readback immediately and after a three-second pause. The firmware memory map confirmed release.

For Apollo collaborators, the useful result is that the exported video conversion and argument placement routines worked with a second Qualcomm phone's firmware. The tree used a Bolt fixture and the image span was synthetic. The test stayed in EFI. It exercised neither kernel entry nor GPU presentation, touch or storage. The Mi 10T's display freeze still needs a separate reproduction.

The next shared display check should compare a padded 1080 × 2400 test surface with the Razer's measured 1440 × 2560 surface. Check row boundaries and visible frame changes independently of GPU completion signals.
