# HAVEN B3Z input-only probe (candidate v0.2.1 / 133)

This separate development branch explores wall inputs after the user confirmed audible relay operation in both directions for approximately 2 seconds. It does not replace the required electrical output/interlock tests. The installed v132 remains unchanged.

The compile-only input probe reuses the no-relay diagnostic configuration and activates input observation only if the CRC-valid factory metadata exactly matches the tested unit's relay IDs, active levels and input IDs. It configures PC2 and PB5 as inputs without internal pulls, samples at intervals of at least 20 ms, requires three matching samples, and counts stable transitions. Neither input can dispatch a cover command. No reset button, status LED or relay output is configured. Floating inputs or unexpected levels are possible; an internal pull or polarity must not be inferred from this experiment alone.

Read-only Basic attributes, endpoint 1:
- 0xFF13 (65299): uint8, raw stable input bitmask; bit 0 = PC2, bit 1 = PB5, 255 = unavailable.
- 0xFF14 (65300): uint32, PC2 stable edge counter.
- 0xFF15 (65301): uint32, PB5 stable edge counter.

Initial stable state is not counted as an edge. Counters are volatile and not electrical feedback. This is a compile-only candidate, not an approved OTA artifact. Motor remains disconnected, automations disabled and qualified enclosed measurement setup required. No pin changes or test on additional modules. Separate local input polarity validation precedes actual switch integration. The production switch reversal and motor reversal remain independent persistent settings.
