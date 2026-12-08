# HAVEN B3Z Cover v0.2.0 — motor-disconnected bench candidate

Based on the CRC-valid factory metadata returned by the first real B3Z, not a reference-device assumption. Relay 1 candidate PD2, relay 2 candidate PC3, both active-high. The provisional mapping assigns relay 1 to OPEN and relay 2 to CLOSE; the physical direction has not been measured.

The bench compile flag HAVEN_B3Z_COVER_BENCH fixes the configuration to one cover endpoint and no local inputs or LED outputs. It ignores stored pin configuration and cover calibration values, makes configuration and cover settings read-only, preloads inactive GPIO latches before enabling Telink cover outputs, limits an isolated test pulse to 2 s and sets the reversal interval to 1000 ms. Position percentages are not physical measurements and percentage movement is disabled. Neither value is a production motor specification. STOP immediately cancels queued movement in this bench mode.

The physical motor remains disconnected. Only a qualified, enclosed, instrumented setup with independent observation of both outputs is suitable. The test must confirm both inactive on startup, reset, STOP and timeout, actual relay channel mapping and measured break-before-make. Do not reconnect a motor or enable the wall inputs yet. The factory fields i_bt1=C2 and i_bt2=B5 do not establish active polarity; the local input path must be separately validated. A software interlock is not an independent hardware interlock.

The temporary custom-to-custom OTA envelope uses manufacturer 4417, image type 48000, version 132. Verify the currently running device actually reports the custom OTA identity before using any next image. Zigbee2MQTT can still display the conversion header version 0xFFFFFFFF from cached update state. Do not use the stock conversion envelope a second time.

CI compiles the dedicated host and Telink bench target and verifies the temporary OTA payload. No OTA artifact is uploaded by this workflow and no production entry or global index is enabled. All hardware gates remain pending. The diagnostic image is still the known working installed image.
