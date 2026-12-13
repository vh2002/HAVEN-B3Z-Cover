# HAVEN B3Z Cover 1.0.0-rc.3 / build 143

Qualification package for isolated, load-disconnected test devices; not a public production release or electrical approval.

## Select the correct image
| Source | File | OTA manufacturer / image type / outer version |
|---|---|---|
| HAVEN v140/v141/v142 | HAVEN-B3Z-COVER-v143-CUSTOM-TEST.zigbee | 4417 / 48000 / 143 |
| Original NOUS B3Z, TS0002 / _TZ3000_aaifmpuq, HW 1, app 130 | HAVEN-B3Z-COVER-v143-STOCK-TEST.zigbee | 4417 / 54179 / 4294967295 |

Both images contain the same application (1.0.0-rc.3, build 143). The stock conversion wrapper uses the upstream sentinel 0xffffffff; it is not the installed custom application version. Do not select by image type alone: verify model, manufacturer, hardware and stock version as well. If the stock device differs, stop. The earlier diagnostic conversion succeeded on one matching unit; direct stock-to-RC is not yet demonstrated.

Use a dedicated isolated test setup with all loads disconnected and a qualified recovery plan. Do not use a global or forced OTA index, or distribute to other units. Back up the Zigbee2MQTT configuration and record the v140 settings. A coordinator backup is not a stock flash backup. Use targeted manual OTA selection only; no automatic OTA is enabled by the new converter. If recovery is unavailable, do not flash the stock test unit. Check SHA256SUMS and OTA-HEADERS.json.

Use haven_b3z_cover.mjs as the only matching custom converter (replace older HAVEN converter definitions, retain stock definition). Re-interview and reconfigure after update, if necessary. Expected identity: HAVEN-B3Z-COVER / aaifmpuq, 1.0.0-rc.3 / 143. Do not assume retained MQTT state is device feedback.

## Acceptance A: custom v140/v141/v142 -> v143
- A01: OTA, re-interview, model and firmware version correct.
- A02: both outputs off at startup, existing valid parameters retained, position unknown.
- A03: one cover entity in Z2M and HA; no legacy diagnostic entities active after discovery cleanup.
- A04: configuration and reference readback correct; no new motion from configuration writes.
- A05: repeat F04–F13 from the v140 procedure on isolated setup and verify unchanged behavior.

## Acceptance B: matching stock -> v143
- B01: record stock identity, OTA metadata and recoverability before updating.
- B02: OTA completes, device starts and re-interviews with new custom identity.
- B03: outputs off, uncommissioned, position unknown; no inherited test parameters.
- B04: configuration and persistence function as documented.
- B05: repeat F02–F14 on isolated setup; check local control and Zigbee/HA behavior.
- B06: verify no unexpected actuation or reboot loops, and record any network re-pairing requirement.

The time-derived position is an estimate, not sensor feedback. Stop qualification if unexpected output states or failures appear. These checks cover installation and software functionality; they do not establish suitability for motor loads. Public production release is a separate decision.

## RC3-specific regression (isolated setup)
- R01: reboot; outputs stay off, position unknown; STOP does not start anything.
- R02: unknown + OPEN/100% -> one full upper interval, no second leg.
- R03: unknown + CLOSE/0% -> upper reference, both outputs off for at least 1 s, then configured closing interval; no second command needed.
- R04: unknown + 25%, 50%, 75% -> upper reference, dead time, proportional closing interval; target reached in the time estimate.
- R05: STOP during reference or conflict cancels target and keeps position unknown.
- R06: STOP during dead time cancels pending second leg; position remains estimated 100%. STOP during second leg stops normally.
- R07: restart in either leg or dead time; no automatic restart or retained target, settings remain stored.
- R08: local UP/DOWN and independent reversals; second leg waits for buttons released.
- R09: actual Home Assistant commands at unknown position and automation issuing one target; no optimistic target reporting. Converter unchanged, HA unknown-position usability still needs confirmation.
- R10: no new remote target replaces a busy sequence; STOP always takes priority.
Position remains a time estimate, not sensor feedback. Position persistence and metering deferred. No motor loads in this qualification. See [reference design and RC3 revision](HAVEN-B3Z-rc2-upper-reference.md).
