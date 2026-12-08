# NOUS B3Z: first hardware diagnostic result (2026-12-08)

Tested target: TS0002 / _TZ3000_aaifmpuq, original application/OTA version 130, converted to HAVEN-B3Z-DIAG using the v0.1.0 BENCH-ONLY artifact (run 47948530681). OTA completion at 21:17:18 CET; subsequent announce and successful Basic reads confirmed the custom application started. Original device identity was replaced by the diagnostic identity. One unit tested, no general hardware compatibility claim.

Two successive reads at 21:21:49–51 and 21:21:59–22:01 CET returned identical data:

- Flash size: 1048576 bytes.
- Factory status: 0 (CRC-valid candidate).
- Snapshot: `020D0B0101----0A05----04060000--------`.

Decoded factory metadata:

```json
{
  "ch_num": 2,
  "rl1_pin": 13,
  "rl2_pin": 11,
  "rl1_lv": 1,
  "rl2_lv": 1,
  "bt1_pin": null,
  "bt2_pin": null,
  "i_bt1": 10,
  "i_bt2": 5,
  "bt1_lv": null,
  "bt2_lv": null,
  "total_bt_pin": 4,
  "netled1_pin": 6,
  "netled1_lv": 0,
  "bt_type": 0,
  "rl_on1_pin": null,
  "rl_off1_pin": null,
  "rl_on2_pin": null,
  "rl_off2_pin": null
}
```

Using the upstream helper's Tuya numeric pin map (not an independent electrical measurement): rl1 D2, rl2 C3, i_bt1 C2, i_bt2 B5, total_bt B4, netled1 B6. Stored relay levels are 1, LED level is 0. No individual input levels are present. No latching-relay fields present. These are candidates, not an electrically validated hardware map. Direction assignment, input pull/polarity, relay contact behavior at startup/reset and measured interlocking remain unverified.

The original configuration sector survived conversion and is readable through the diagnostic application. Actual active firmware slot and subsequent custom-to-custom OTA behavior have not been independently measured. No additional device flash or production profile is enabled. Keep the motor disconnected until qualified electrical testing of a separate cover build is complete. Old MQTT fields are cached state and cannot establish actual relay contacts.
