# HAVEN B3Z Diagnostic — hardware test gate

## Verified software baseline

Commit `4a403553ada82fdb6cb76365c0a11d1ab7e28ece`:
- [Full host suite and formatting](https://github.com/vh2002/HAVEN-B3Z-Cover/actions/runs/47946995207): success.
- [Telink compile and both temporary OTA envelope checks](https://github.com/vh2002/HAVEN-B3Z-Cover/actions/runs/47946995268): success.

This is a software baseline, NOT an approved OTA release. The conversion image is not distributed. The database entry remains disabled. No changes were made to deployed devices.

## Stage A — read-only preflight on the existing stock device

Record the current Zigbee2MQTT device information for the exact test unit: IEEE address, model, manufacturer, hardware version, application version, endpoints and OTA metadata. Expected target from earlier observations: TS0002 / _TZ3000_aaifmpuq, application version 130, OTA manufacturer 4417 and image type 54179. A mismatch stops the test. The older matching reference firmware is version 74, not the current stock firmware.

Export a Zigbee2MQTT configuration/database backup using its usual supported backup procedure. Keep network credentials and backup contents private. A coordinator backup is NOT a backup of the device firmware or its factory flash. No OTA updates, downgrade, writable attributes, pin probing or changes to installed devices in Stage A.

## Stage B — hardware prerequisites (mandatory before release)

- One isolated test module with **no motor or other load electrically connected**. A dedicated spare is acceptable.
- A qualified person must ensure a safe electrical setup, enclosure, and suitable independent means to measure both relay outputs without exposed live conductors.
- Document how the test can be stopped and the module replaced if it cannot be recovered. Wired recovery may be necessary; stock OTA rollback is not established.
- No global OTA override and no distribution to multiple modules.

The B3Z-specific first flash remains blocked until these prerequisites are confirmed. The original bootloader's initial OTA write and actual flash geometry are unverified. Default high-impedance GPIO settings do not prove relay contacts remain open.

## Stage C — expected read-only diagnostic results, after an approved isolated test

Endpoint 1, Basic cluster 0x0000:
| Attribute | Type | Meaning |
| --- | --- | --- |
| 0xFF10 (65296) | uint32 | flash size in bytes |
| 0xFF11 (65297) | uint8 | probe status |
| 0xFF12 (65298) | char string | 38 ASCII hex characters, two per field; -- means missing |

Firmware code registers these through the existing HAL attribute table with read access and without write permission. Actual over-the-air read behaviour still requires hardware validation.

The offline helper `helper_scripts/decode_haven_diag.py` converts these three returned values into JSON. Status 0 indicates a CRC-valid candidate only; it is not proof of correct pin mapping. Any other status, inconsistent response, unexpected relay activity, loss of communication or reboot loop ends the test. Do not infer missing pins from reference devices. Do not automatically generate or apply a relay configuration.

## Stage D — cover firmware gate

Only after a validated hardware map, relay polarity, local input behaviour and motor-specific reversal delay are established, prepare a separate cover profile and run disconnected-load electrical tests. Check power-up, reset, watchdog, communication loss, conflicting commands, local inputs and measured break-before-make. Position tracking is time based, not absolute feedback. A simulated software interlock does not prove physical interlock; use independently interlocked hardware if the required protection cannot be established.

No rollout to installed motor-connected modules until hardware validation is complete.
