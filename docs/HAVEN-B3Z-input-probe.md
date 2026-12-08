# HAVEN B3Z input-only probe (candidate v0.2.1 / 133)

This separate development branch explores wall inputs after the user confirmed audible relay operation in both directions for approximately 2 seconds. It does not replace the required electrical output/interlock tests. The installed v132 remains unchanged.

The compile-only input probe reuses the no-relay diagnostic configuration and activates input observation only if the CRC-valid factory metadata exactly matches the tested unit's relay IDs, active levels and input IDs. It configures PC2 and PB5 as inputs without internal pulls, samples at intervals of at least 20 ms, requires three matching samples, and counts stable transitions. Neither input can dispatch a cover command. No reset button, status LED or relay output is configured. Floating inputs or unexpected levels are possible; an internal pull or polarity must not be inferred from this experiment alone.

Read-only Basic attributes, endpoint 1:
- 0xFF13 (65299): uint8, raw stable input bitmask; bit 0 = PC2, bit 1 = PB5, 255 = unavailable.
- 0xFF14 (65300): uint32, PC2 stable edge counter.
- 0xFF15 (65301): uint32, PB5 stable edge counter.

Initial stable state is not counted as an edge. Counters are volatile and not electrical feedback. This is a compile-only candidate, not an approved OTA artifact. Motor remains disconnected, automations disabled and qualified enclosed measurement setup required. No pin changes or test on additional modules. Separate local input polarity validation precedes actual switch integration. The production switch reversal and motor reversal remain independent persistent settings.

## v132 user-confirmed functional observations (2026-12-08)

The user reports PASS for OPEN and CLOSE relay response, approximately 2 s automatic timeout, STOP during OPEN and CLOSE, reversal in both directions, approximately 1 s dead time, and both relays OFF after a power cycle. These are functional observations only; no independent time-resolved electrical measurements were supplied.

The accompanying Zigbee2MQTT logs show successful Window Covering default responses (status 0) for OPEN, CLOSE and STOP, with installed_version 132, and a device announce at 22:31:23 CET. They do not measure contacts, relay overlap or actual dead time. In particular, the reversal/STOP command spacing in the supplied logs is not sufficient to establish reversal while energized or STOP before the 2 s timeout. Cached state and commanded motion are not electrical feedback.

## Build 133 review and release gate

The input profile ignores stored pin assignments and declares no cover, switch, LED, or relay in its fixed configuration. Only PC2 and PB5 are initialized by the probe, as inputs with HAL_GPIO_PULL_NONE; Telink HAL disables their output drivers. The existing factory metadata check (CRC-valid candidate, 1 MiB flash, exact relay IDs/levels and input IDs) remains intact. Sampling is at least 20 ms with three matching samples, with volatile edge counters and no cover-command dispatch. Basic attributes remain read-only. This is a source review, not hardware confirmation of relay inactivity during boot, normal operation, or received commands.

The new host test compiles the actual probe C source against mocked GPIO/time and factory-report boundaries. It checks rejection of mismatched metadata, pin/direction/pull configuration, the initial unavailable value, sampling interval and timer wrap, bounce rejection, separate and simultaneous edges, and no output/cover symbols needed by the probe. Existing factory tests cover actual parsing and CRC separately.

**OTA packaging remains blocked.** The required independent enclosed two-channel electrical observation of the outputs, safe startup/reset and measured interlock has not been documented. The compile-only workflow and Makefile packaging guard remain unchanged. No OTA filename, header validation result or deployment permission exists for build 133. The anticipated header identity is manufacturer 4417 (0x1141), image type 48000 (0xBB80), file version 133 (0x00000085); these are intended values only. Keep the v132 reference unchanged and do not deploy, reconnect the motor or enable automations.

## Future Zigbee2MQTT 2.14.4 read procedure (only after release and isolated flash)

Re-interview the exact test device after a verified OTA. On its developer console select endpoint 1, Basic cluster (genBasic / 0x0000), Read, and numeric attribute IDs 65299, 65300 and 65301. If the console does not offer these custom IDs, the existing diagnostic converter must be extended with explicit read-only attribute definitions before using it. Do not write attributes. Capture the idle mask and counters, then observe each held wall input and release independently, followed by both inputs if electrically permitted. A 255 mask means unavailable; stop and investigate. Do not infer input polarity from metadata. Any unexpected relay response ends the test. Independent persistent switch and motor reversal remain future production requirements.

## Prepared read-only Zigbee2MQTT converter (not yet for deployment)

The dedicated `zigbee2mqtt/converters/haven_b3z_input_probe.mjs` matches only model HAVEN-B3Z-INPUT-TEST and manufacturer aaifmpuq, not stock, v131 or v132. It preserves the three existing factory diagnostics and exposes `input_levels` (both_low, s1_high, s2_high, both_high, unavailable), `s1_edges` and `s2_edges`. No switch, cover, relay or write handler is added. Use the per-property Get controls after an approved isolated flash and re-interview; these are on-demand reads, not automatic reports. The counters count both stable transitions, not presses, and reset at reboot. The compatibility workflow uses the same pinned dependencies as the earlier Z2M 2.14.4 converter. Actual device reads are still unverified. No OTA packaging or electrical gate change is included.

## Local switch follow-up

See [HAVEN-B3Z-wall-switch-requirements.md](HAVEN-B3Z-wall-switch-requirements.md) for user-confirmed momentary STOP semantics, conflict-release dead time, independent reversal settings and acceptance cases. This does not enable local commands or change the OTA gate.

## Test fixture confirmation (2026-12-08)

User confirms all six fixture prerequisites: motor and all other loads disconnected, HA automations disabled, touch-safe installation, independent monitoring of both outputs available, safe power-off possible, and recovery or replacement available. Reported existing test method: audible relay operation and multimeter. Record as user confirmation, not independent inspection. No time-resolved two-channel trace or measured minimum physical off interval supplied. Existing mandatory measured-interlock gate remains open; do not generate or distribute build 133 OTA yet. Obtain a qualified two-channel measurement in the enclosed load-disconnected fixture, including immediate STOP, early reversal in both directions, timeout, cancellation and reset. Do not connect a motor or attach an earth-referenced oscilloscope directly to live mains.

## Subsequent two-channel measurement report and prepared OTA workflow

The user subsequently reported performing a two-channel measurement with a handheld oscilloscope, in addition to the earlier multimeter/audible observation and confirmed fixture prerequisites. Previous functional results were all reported PASS. No oscilloscope trace, measured minimum interval, measurement points or explicit cancellation-test outcome has been supplied. Do not invent these values or independently certify the hardware. The separate bench-host regression (run 48178394073), general tests (48178393910) and target compilation (48178393690) all succeeded.

The manual workflow `.github/workflows/haven-input-probe-ota.yml` prepares packaging using the same envelope checks as the v132 bench. It is not triggered by pushes and requires explicit operator attestation of the remaining electrical results and measured interval before generating an OTA. The standard Makefile OTA guard and compile-only workflow remain unchanged. Expected (not yet produced) artifact: HAVEN-B3Z-INPUT-v0.2.1-BENCH-ONLY, containing HAVEN-B3Z-INPUT-TEST-v133.zigbee, converter, SHA256/SHA512, source commit and operator attestation. This is not a production release; only the one enclosed motor-disconnected test unit may be used, with existing automations disabled and qualified monitoring. Verify custom OTA identity 4417/48000 and installed version 132 before flashing. No global OTA index.

## Operator attestation — 2026-12-08, later report

The operator explicitly reports all four electrical checks passed: no overlap, dead time in both directions, STOP/timeout/restart without unexpected output activation, and STOP cancels pending movement. Approximate minimum measured dead time: 1000 ms, handheld two-channel oscilloscope. All six fixture prerequisites were previously confirmed. Specific measurement points, probe model and traces were not supplied; this is operator-reported evidence, not independent verification. See [operator attestation](test-results/HAVEN-B3Z-v132-operator-attestation.json).

On this basis the user requested packaging of the isolated input-only v133 candidate. The existing gated OTA workflow now also accepts a push of this explicit attestation, checks the recorded results and requires firmware/test/converter sources identical to the already reviewed commit. This is a limited bench packaging decision, not approval of motor connection, rollout, or production firmware. Packaging still requires successful target compilation and OTA envelope checks. Keep the motor disconnected, automations disabled, and qualified independent output monitoring in place. The normal OTA Makefile guard and compile-only workflow remain unchanged.
