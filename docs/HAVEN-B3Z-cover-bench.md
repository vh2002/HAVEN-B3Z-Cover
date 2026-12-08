# HAVEN B3Z Cover v0.2.0 — motor-disconnected bench candidate

Based on the CRC-valid factory metadata returned by the first real B3Z, not a reference-device assumption. Relay 1 candidate PD2, relay 2 candidate PC3, both active-high. The provisional mapping assigns relay 1 to OPEN and relay 2 to CLOSE; the physical direction has not been measured.

The bench compile flag HAVEN_B3Z_COVER_BENCH fixes the configuration to one cover endpoint and no local inputs or LED outputs. It ignores stored pin configuration and cover calibration values, makes configuration and cover settings read-only, preloads inactive GPIO latches before enabling Telink cover outputs, limits an isolated test pulse to 2 s and sets the reversal interval to 1000 ms. Position percentages are not physical measurements and percentage movement is disabled. Neither value is a production motor specification. STOP immediately cancels queued movement in this bench mode.

The physical motor remains disconnected. Only a qualified, enclosed, instrumented setup with independent observation of both outputs is suitable. The test must confirm both inactive on startup, reset, STOP and timeout, actual relay channel mapping and measured break-before-make. Do not reconnect a motor or enable the wall inputs yet. The factory fields i_bt1=C2 and i_bt2=B5 do not establish active polarity; the local input path must be separately validated. A software interlock is not an independent hardware interlock.

The temporary custom-to-custom OTA envelope uses manufacturer 4417, image type 48000, version 132. Verify the currently running device actually reports the custom OTA identity before using any next image. Zigbee2MQTT can still display the conversion header version 0xFFFFFFFF from cached update state. Do not use the stock conversion envelope a second time.

CI compiles the dedicated host and Telink bench target and verifies the temporary OTA payload. The workflow now packages an isolated bench-only artifact after successful checks. No production entry or global index is enabled. All hardware gates remain pending. The diagnostic image is still the known working installed image.

## Production requirement: independent direction reversal (user request)

Expose two independent persistent settings: wall-switch direction reversal and motor direction reversal. Reuse the existing cover-switch `reversal` setting and cover `motor_reversal` setting rather than changing the GPIO map. Wall-switch reversal swaps the logical OPEN/CLOSE input commands only; motor reversal swaps the logical relay assignment only. Changes must be made while stopped, cancel pending motion, and not trigger movement or reinterpret a held button. Both settings must survive reboot and work without HA or MQTT. Test all four combinations, both-button STOP, change while held, and restart. Keep the bench profile unchanged with local inputs disabled until input polarity and electrical function are validated.

## OTA identity verified on real diagnostic hardware

On 2026-12-08 at 21:35:18 CET the tested B3Z answered the explicit OTA check with manufacturerCode 4417, imageType 48000, fileVersion 131. Zigbee2MQTT returned NO_IMAGE_AVAILABLE and corrected its cached version from 0xFFFFFFFF to 131. This establishes that the diagnostic OTA client advertises the expected custom identity, not that custom-to-custom transfer or boot has already succeeded.

The next bench package is HAVEN-B3Z-COVER-v0.2.0-BENCH-ONLY. It contains the version 132 custom OTA file and a dedicated converter with read-only commanded-motion telemetry, no exposed cover or relay set handler. Its state is not independent feedback from the relay contacts. Before applying the package, isolate the single tested module from any load, disable existing automations targeting it, and ensure the qualified electrical bench prerequisites above remain satisfied. Retain the diagnostic converter until after a successful re-interview. No stock conversion, downgrade or global OTA override is needed.

## Real hardware OTA 131 -> 132 confirmed

On 2026-12-08 at 21:57:41 CET the module returned upgradeEndRequest status 0 for custom image type 48000, version 132. Transfer size 181682 bytes, reported duration 950 seconds. Device announce followed at 21:57:42; the interview read build 0.2.0 and model HAVEN-B3Z-COVER-TEST. Endpoint 1 descriptor reports server clusters 0x0000 and 0x0102 and client cluster 0x0019. The initial data-confirm error 205 recovered on retry. At 21:58:26 the lift percentage read returned 50 (synthetic bench position). The generated Zigbee2MQTT definition also exposes tilt although the device does not implement attribute 0x0009; read status 0x86 is expected. Install the supplied read-only bench converter to replace the generated definition, leaving motor and automations disconnected/disabled. No measured relay results are present in these logs; physical output verification remains pending. Do not equate cached state_l1/state_l2 with current physical contact states.

## First audible relay response on physical B3Z

User confirmed that both separately issued OPEN and CLOSE commands caused audible relay pull-in and release, with approximately two seconds of energization each. The corresponding 2026-12-08 logs show successful ZCL default responses at 22:17:37 and 22:18:02 CET. The read-only commanded-motion attribute returned stopped at 22:16:31. This establishes basic functional response to both commands, not physical channel identity, contact isolation, precise pulse duration, or measured break-before-make. Do not mark the electrical verification gate passed. No motor reconnection or rollout is authorized by this result. The next physical gate is independent two-channel contact/output observation during STOP, rapid reversal, timeout and restart on an enclosed disconnected-load fixture. Local wall-switch polarity and reversal remain separate requirements.

## Additional user-confirmed functional tests (2026-12-08)

The user reports PASS for both directions, approximately 2 s timeout, STOP during both directions, both reversal directions, approximately 1 s reversal pause and both relays OFF after power cycle. The supplied Zigbee2MQTT logs confirm successful command responses and re-announcement, not contact timing. These observations do not satisfy the independent electrical measurement gate. The v132 implementation and existing release gates remain unchanged; see the input-probe document for the build 133 review.
