# HAVEN B3Z Cover 1.0.0-rc.1 / build 141

Qualification package for isolated, load-disconnected test devices; not a public production release or electrical approval.

## Select the correct image
| Source | File | OTA manufacturer / image type / outer version |
|---|---|---|
| HAVEN v140 | HAVEN-B3Z-COVER-v141-CUSTOM-TEST.zigbee | 4417 / 48000 / 141 |
| Original NOUS B3Z, TS0002 / _TZ3000_aaifmpuq, HW 1, app 130 | HAVEN-B3Z-COVER-v141-STOCK-TEST.zigbee | 4417 / 54179 / 4294967295 |

Both images contain the same application (1.0.0-rc.1, build 141). The stock conversion wrapper uses the upstream sentinel 0xffffffff; it is not the installed custom application version. Do not select by image type alone: verify model, manufacturer, hardware and stock version as well. If the stock device differs, stop. The earlier diagnostic conversion succeeded on one matching unit; direct stock-to-RC is not yet demonstrated.

Use a dedicated isolated test setup with all loads disconnected and a qualified recovery plan. Do not use a global or forced OTA index, or distribute to other units. Back up the Zigbee2MQTT configuration and record the v140 settings. A coordinator backup is not a stock flash backup. Use targeted manual OTA selection only; no automatic OTA is enabled by the new converter. If recovery is unavailable, do not flash the stock test unit. Check SHA256SUMS and OTA-HEADERS.json.

Use haven_b3z_cover.mjs as the only matching custom converter (replace older HAVEN converter definitions, retain stock definition). Re-interview and reconfigure after update, if necessary. Expected identity: HAVEN-B3Z-COVER / aaifmpuq, 1.0.0-rc.1 / 141. Do not assume retained MQTT state is device feedback.

## Acceptance A: custom v140 -> v141
- A01: OTA, re-interview, model and firmware version correct.
- A02: both outputs off at startup, existing valid parameters retained, position unknown.
- A03: one cover entity in Z2M and HA; no legacy diagnostic entities active after discovery cleanup.
- A04: configuration and reference readback correct; no new motion from configuration writes.
- A05: repeat F04–F13 from the v140 procedure on isolated setup and verify unchanged behavior.

## Acceptance B: matching stock -> v141
- B01: record stock identity, OTA metadata and recoverability before updating.
- B02: OTA completes, device starts and re-interviews with new custom identity.
- B03: outputs off, uncommissioned, position unknown; no inherited test parameters.
- B04: configuration and persistence function as documented.
- B05: repeat F02–F14 on isolated setup; check local control and Zigbee/HA behavior.
- B06: verify no unexpected actuation or reboot loops, and record any network re-pairing requirement.

The time-derived position is an estimate, not sensor feedback. Stop qualification if unexpected output states or failures appear. These checks cover installation and software functionality; they do not establish suitability for motor loads. Public production release is a separate decision.
