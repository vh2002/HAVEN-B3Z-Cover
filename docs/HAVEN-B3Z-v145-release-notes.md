# HAVEN B3Z Cover 1.0.1-rc.1 — timer rollover hotfix (build 145)

Pre-release for isolated functional qualification. Not an automatic production update.

## Fixed
The previous Telink timebase reset approximately every 268.435 seconds when the raw 32-bit 16 MHz hardware timer wrapped. This could incorrectly trigger Runtime Fault and Output Fault during travel. The new implementation accumulates raw unsigned tick differences with fractional carry and protects the accumulator against interrupt-context access. The reported synchronized stoppages are consistent with this defect; the supplied log does not capture the actual fault instant.

## Unchanged
Cover control, configuration storage, converter, relay interlock, reversal dead time, maximum runtime and fault latching remain unchanged. No automatic movement on power return. No fault bypass or automatic fault reset.

## Verification
- Host regression: 260 passed, 6 skipped, including actual HAL code with simulated raw timer wraps and three concurrent 19 s simulated movements.
- Full Telink compilation, converter tests, OTA metadata and payload checks: passed.
- CI: https://github.com/vh2002/HAVEN-B3Z-Cover/actions/runs/49666717240
- Physical target verification: pending. The change is not risk-free simply because it is a bug fix.

## Test scope
For an existing HAVEN device, the UPDATE-TEST file is the matching wrapper. The separate STOCK-TEST file is retained in the CI artifact, not promoted as a public installation path for this candidate. Use an isolated spare with motor loads disconnected for qualification; verify relay exclusivity, timed stops, STOP and reversal, and reference-followup across several real timer wraps. Do not rely on this modified controller for required egress. Independent electrical suitability is not established.

The stable v1.0.0 release and its online OTA index are unchanged. This pre-release is not included in the stable online OTA channel.
