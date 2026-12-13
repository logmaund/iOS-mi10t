# RazerLink bench log, 2026-12-13

The starting Test 05 firmware matched the saved application on the ESP32-S3. The app-only update was verified at 0x10000. The Test 05 disk reconstructed from both bridge builds has SHA-256 `e6c81fb28f7c268030f52d8ab6931da9b6d75146cdaa99e96a13b81331e81231`.

| Run | Observation |
| --- | --- |
| Mac | The Swift controller passed a C++ packet test for all three keys, modified data, invalid length, expired and reused requests and disarmed state. |
| QEMU | The identical disk showed five steps and requested PASS05 with a disk present at boot and after hotplug. Without graphics the guest requested STOP05. |
| ESP32 boot 74 | Bluetooth and COM agreed on disk mode. An Enter request was refused before transmission. |
| ESP32 boots 85 and 86 | The Razer was on the Simple Init grid. Bluetooth reported menu idle and zero acknowledgements. The Mac blocked Down. Boot 86 saved USB configuration and a sector zero read, with zero EFI sectors. |
| ESP32 boot 92 | The revised build passed flash verification. Bluetooth and COM agreed on disk mode. |
| ESP32 boot 94 | COM was disconnected. Bluetooth reported a startup USB event, then menu armed and USB configured. One Down press and release advanced the acknowledgement from 0 to 1. The operator confirmed the highlight moved off Mass Storage in Simple Init. No Enter or Up was sent. |

The first build could latch a disconnect before the keyboard had ever become ready. The original status packet cannot establish whether that happened on the Razer. The revised firmware waits for stable readiness and reports the reason for a blocked request. The observed highlight change confirms Down on the graphical grid. The white setup page, Up and Enter remain untested with this bridge. These tests do not establish a kernel boot.
