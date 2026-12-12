# HAVEN B3Z Cover – 1.0.0 release preparation

Status: source-level release candidate, build 141, not a published production motor firmware. v140 functional acceptance: 14/14 operator-reported PASS. The operator reports successful motor-connected operation throughout development; no independent electrical approval is established.

## Changes
- Stable proposed model identity HAVEN-B3Z-COVER; firmware version 1.0.0-rc.1 / build 141.
- No changes to the v140 controller, GPIO mapping, interlock, time limits, or NVM item 38.
- Clean standalone converter, matching only v140 and the proposed v141 identity.
- One cover entity, separate opening/closing times in seconds, maximum time, independent reversal settings, apply and manual reference.
- Raw GPIO, run duration, and duplicate applied settings omitted from normal discovery and MQTT output. Developer converter remains available for detailed diagnostics.
- Essential configuration result, commissioning, storage and fault indicators retained. The position is a time estimate, not sensor feedback.

## Compatibility
Use only one converter for the matching fingerprint. The clean converter is a replacement for the existing v140 qualification converter, not a second simultaneous definition. The firmware maintains existing v140 configuration storage; the position remains unknown after restart. Stock-to-custom migration has not been validated by these results.

## Release status
The compile-only CI verifies the proposed identity and clean UI. No automatic OTA index, production OTA binary, or public production release is created. The existing test artifacts and development history are unchanged. Public source documentation must retain upstream license and acknowledgements. Actual motor-load suitability remains separately unverified; this source candidate is not an approval for installation or operation.

See [functional results](test-results/HAVEN-B3Z-v140-functional-results.json) and [converter](../zigbee2mqtt/converters/haven_b3z_cover.mjs).
