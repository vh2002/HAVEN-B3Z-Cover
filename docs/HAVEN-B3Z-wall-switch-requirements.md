# HAVEN B3Z local momentary switch behavior — production requirements

User requirements recorded 2026-12-08. Specification only; no changes to the v132 bench or v133 input-only firmware. Input polarity and electrical isolation must be validated before enabling local commands.

## Logical behavior

- Two debounced momentary inputs, logically OPEN and CLOSE. Wall-switch reversal swaps the logical input assignments only; motor reversal independently swaps the output assignments only. Both settings persist, and neither changes the physical GPIO map.
- A new single press from idle requests movement in its logical direction. Releasing a single momentary button does not stop or repeat movement.
- A new press of either button during motion issues immediate STOP and cancels all pending motion; it does not automatically reverse. A subsequent distinct press may request movement after the dead time.
- Both buttons active: immediately STOP, cancel pending motion, prohibit both outputs and suppress new motion commands while the conflict exists. Evaluate a debounced two-input snapshot, not independent callbacks that could briefly start the opposite output.
- After an established both-button conflict, if exactly one remains active, treat it as a new conditional request in that direction, subject to the full remaining dead time since the last output turned off. This is the proposed interpretation of the user's requirement. If the remaining button is released before execution or both become active again, cancel the request. Both released directly from conflict: stay stopped.
- A distinct single press queued during dead time is a latched momentary command; ordinary release does not cancel it. A further press or STOP cancels it. Conflict-release requests are different: they require the remaining button still active when executed.
- Never shorten the dead time for repeated presses or conflicting sources. STOP always acts immediately. Start from idle after reboot only after observing both inputs released; no retained or queued movement. Reversal settings changes while stopped only, cancel queued movement and rearm after release. Local behavior must work without network/HA.
- Zigbee and local requests share one movement arbiter; both-button inhibition and STOP have priority, including during pending movement. No independent relay paths. Relay outputs may never be commanded active simultaneously.
- Initial test dead time 1000 ms (v132 reference); production value must meet motor specifications. Measure physical output timing before connecting a motor.

## Acceptance matrix

All timing assertions are software expectations until separately measured electrically. Use host tests first, then motor-disconnected isolated hardware.

| ID | Starting state / stimulus | Required result |
|---|---|---|
| W01 | Idle, OPEN press/release | OPEN continues, no repeat while held |
| W02 | Idle, CLOSE press/release | CLOSE continues, no repeat while held |
| W03 | OPEN moving, OPEN press | Immediate STOP, no pending motion |
| W04 | OPEN moving, CLOSE press | Immediate STOP, no automatic reversal |
| W05 | CLOSE moving, CLOSE press | Immediate STOP, no pending motion |
| W06 | CLOSE moving, OPEN press | Immediate STOP, no automatic reversal |
| W07 | Both stable inputs active from idle | Neither output starts |
| W08 | Both active while moving either direction | STOP, both outputs inactive, pending motion canceled |
| W09 | Both held, release CLOSE only | OPEN request; no output until dead time elapsed and OPEN still active |
| W10 | Both held, release OPEN only | CLOSE request; symmetric to W09 |
| W11 | Both released together | Stay stopped |
| W12 | Conflict-release request pending, remaining button released or conflict returns | Cancel pending request; stay stopped |
| W13 | STOP then distinct opposite press before dead time elapsed | Queue at most one request; never start early |
| W14 | Additional press or Zigbee STOP while queued | Cancel pending movement; no delayed restart |
| W15 | Zigbee movement while both held | No movement; no queued replay after release |
| W16 | Fast alternating presses and contact bounce | No overlap, no dead-time bypass, no spurious restart |
| W17 | Power-up/reset with either or both held | No movement until release and new valid press |
| W18 | All four switch/motor reversal combinations | Correct independent mapping; invariant unchanged |
| W19 | Settings change with held input or pending request | No unexpected motion; cancel pending/rearm after release |
| W20 | Network unavailable and later reconnects | Local behavior unchanged; no stale-command restart |
| W21 | End-of-travel/timeout then new press | Respect stopped state, dead time, and travel limits |
| W22 | Concurrent local and Zigbee commands | STOP/conflict priority; one arbiter and no overlap |

## Existing code gap

The generic cover-switch implementation currently stops a momentary command when it matches the movement direction, but can dispatch the opposite direction during motion. Its momentary release handler also intentionally ignores a release leaving one button held. These behaviors must not be reused unchanged for HAVEN. Keep v133 input-only; implement and test the HAVEN-specific behavior in a later isolated profile after input polarity is known. Do not claim hardware validation from a software test.

## Next hardware gate

Before releasing build 133, record the exact single isolated unit, no load/motor, disabled automations, enclosed electrical setup with qualified independent output monitoring, safe power-off and recovery/replacement plan. The currently documented OTA gate also requires independent electrical output/interlock observations; do not mark it passed from audible or Zigbee logs. No OTA packaging or production deployment is authorized by this specification.

## Installed motor inventory (user confirmation, 2026-12-08)

Schellenberg MAXI STANDARD 10 Nm (manufacturer article 20610) in all other rooms; MAXI STANDARD 15 Nm (20615) in living room and bedroom. Manufacturer specifications list 112 W / 0.49 A and 133 W / 0.60 A respectively, 230 V AC, 15 rpm, mechanical end limits and 4 min short-time duty. Manufacturer safety instructions require at least 20 min cooling after thermal trip. Set each shutter travel time independently; do not infer position from torque or nominal rpm. Retain 1000 ms as a bench-test dead time only; exact manufacturer minimum reversal interval not verified. Before motor connection verify actual relay motor/inductive rating including starting current, motor-specific requirements, and measured electrical break-before-make. Do not equate nameplate current with starting or contact switching current.

Sources: https://www.schellenberg.de/rollladenantriebe/rollladenmotoren/rollladenmotoren-standard/20615/ ; https://schellenberg-shop.de/rollladenantriebe/rollladenmotoren/rohrmotoren-standard/ ; https://www.schellenberg.de/fileadmin/Products/DE/All_Products/20615/sicherheitshinweise-20615-mta2.pdf (German page 6).

## v133 actual device results (2026-12-09)

OTA 132 -> 133 succeeded, software build 0.2.1, model HAVEN-B3Z-INPUT-TEST, one endpoint with Basic server and OTA client. User-reported read-only test:

| Physical switch | Raw mask | PC2 edges | PB5 edges |
|---|---:|---:|---:|
| Released | 3 | 0 | 0 |
| UP pressed | 1 | 0 | 1 |
| UP released | 3 | 0 | 2 |
| DOWN pressed | 2 | 1 | 2 |
| DOWN released | 3 | 2 | 2 |
| Both pressed | Not physically testable | — | — |
| Released | 3 | 2 | 2 |

Both inputs active low. PB5 = physical UP (bit 1), PC2 = physical DOWN (bit 0). Keep input reversal independent of output reversal. Existing rocker mechanically prevents simultaneous press; user explicitly requires software conflict handling retained for mechanical interlock failure/aging. Do not defeat the mechanical interlock to test. No physical both-pressed observation claimed.

## Next implementation step: host-only arbiter

`experiments/haven_wall_arbiter.{h,c}` is a separately testable candidate state machine with no GPIO, Zigbee, scheduler, flash or NVM integration. Inputs are already debounced atomic snapshots. It models immediate local STOP, conflict suppression, conditional release requests, latched single-press requests, STOP priority, 1000 ms from last OFF, 2000 ms maximum bench pulse, startup arming and independent logical reversals. Outputs are symbolic only (bit 0 UP relay, bit 1 DOWN relay). Host test `tests/test_haven_wall_arbiter.py` compiles the model and C assertions for the listed scenarios. Actual firmware integration still needs a single arbiter for every local/remote path, atomic sampling/debounce and raw conflict handling, scheduler/timeout regression, persistent settings later, and electrical validation. No target build or OTA for v134 is enabled by these files. Existing v132/v133 targets unchanged.

## v134 combined bench integration candidate (compile-only)

The separate HAVEN_B3Z_WALL_BENCH flag requires the diagnostic and input probe flags, router build, and excludes the legacy cover bench. Model HAVEN-B3Z-WALL-TEST, build 0.2.2 / 134. Fixed empty generic pin config; only the new adapter configures outputs after the existing metadata/input initialization check. The original input debounce remains intact. Basic diagnostics remain read-only; endpoint 1 adds a minimal Window Covering command handler with commanded-motion readback (not position). Raw dual-low samples stop immediately in the adapter; only a confirmed dual-input conflict may release into a conditional direction request. No start during an unsettled raw snapshot. STOP and software timeout are serviced by the same state machine; actual latency depends on the cooperative task loop. No percentage commands, writable reversal settings, NVM changes or physical feedback. Both logical reversals remain in the core for later integration, default false.

The new workflow compiles and checks the converter but deliberately creates no OTA. Target and mocked adapter regressions must pass before packaging is considered. v132 and v133 build flags remain available. No motor connection, deployment to other modules, or claim of physical verification. The physical both-button failure remains untested and must be represented by software injection rather than defeating the installed rocker.

## v134 disconnected-load bench procedure (after successful gated packaging)

Do not defeat the mechanical interlock. Keep the existing single test unit enclosed, motor and all loads disconnected, HA automations disabled, independent output monitoring and recovery available. Do not reuse the previous v132 electrical result as verification of v134. Before issuing commands, verify no output activation during reboot and that the v134 model, build, factory diagnostics, stable input mask, and read-only commanded motion are as expected. Observe both output channels independently throughout; any unexpected activation, overlap, timing error or loss of control stops the test. No production authorization.

1. With both wall buttons released, wait for arming and the startup off interval. Confirm stopped.
2. Press UP, release; verify UP only, automatic OFF at approximately 2 s. Repeat DOWN after the dead time.
3. While running UP, press UP again; verify immediate STOP and no restart. Repeat DOWN/DOWN.
4. While running UP, press DOWN once; verify STOP, not reversal. Repeat DOWN/UP.
5. After STOP, release and give a new single press inside the remaining 1 s dead time; verify no early activation. Cancel a pending movement with STOP and verify no late restart. Repeat in both directions.
6. Use Zigbee endpoint 1 Window Covering commands UP/DOWN/STOP to verify the shared arbiter, both reversal directions, STOP cancellation and interaction with a local press. Direct Zigbee opposite command is intentionally a stop followed by a queued opposite direction; local opposite press is STOP only. Percentage commands are denied.
7. Power-cycle with buttons released, and with one button held if this can be done without changing the safe setup. No automatic movement before a release and new valid request.
8. Confirm the 2 s maximum software pulse, minimum measured OFF interval, and no overlapping electrical outputs. Note software loop latency and actual relay contact behavior separately. The both-pressed failure is simulated by host tests only; no physical interlock bypass.

Use the read-only converter `haven_b3z_wall_bench.mjs`, not the v133 input-only fingerprint. Diagnostics describe requested motion, not physical position or electrical feedback. This compile-only stage does not change the OTA release gate or enable calibration, persistent settings, or motor use.

## Gated v134 bench package preparation

The separate one-request OTA workflow is triggered by the recorded v134 bench request. It checks the fixed reviewed source revision, prior user-confirmed isolated fixture and v132 measurement record (historical only), v133 input results, formatting, full host tests, legacy bench regression, v134 target compile, pinned converter compatibility and OTA container/CRC before uploading. The Makefile experimental OTA guard and compile-only workflows are unchanged. Expected file HAVEN-B3Z-WALL-TEST-v134.zigbee, custom manufacturer 4417, image type 48000, version 134, update from installed 133 only. This package is a candidate for the existing last-free single-module bench, not an electrical pass or production release. The v134 physical acceptance procedure above still applies. No global OTA index, no rollout, no connected motor.

## v134 user-reported functional acceptance (2026-12-09)

All 12 UI hardware checklist items W01–W12 passed (see [results](test-results/HAVEN-B3Z-v134-hardware-results.json)). These UI IDs are distinct from the original host acceptance matrix. S1 reliable; occasional S2 missed or double response during incomplete presses was attributed by the user to a binding faceplate, improved after reseating. Two edge increments for a complete press and release are normal. No v134 time-resolved electrical measurements or physical Zigbee interaction results were supplied. No production authorization.

## v135 timing trial (0.2.3 / 135)

User explicitly requests reduced dead time and a trial of stronger debounce. Keep v134 behavior available. New HAVEN_B3Z_TIMING_BENCH flag requires the existing isolated wall bench; only this variant uses 500 ms minimum commanded OFF interval, retains 2000 ms maximum bench pulse, and requires four consecutive samples for the both-released state rather than three. All other stable states retain three samples, 20 ms sampling. This is intentionally asymmetric: approx. 60–80 ms to confirm both released versus 40–60 ms for a press, to reduce rearming on release bounce without slowing a valid STOP press. Raw dual-low conflict still trips immediately. No GPIO map, input polarity, output arbitration, ZCL fingerprint or converter changes. Same HAVEN-B3Z-WALL-TEST model so the existing read-only converter remains applicable. Position/calibration and persistent settings remain separate future work.

500 ms is an experimental load-disconnected value only, not a verified motor reversal interval. Manufacturer minimum and relay inductive-load suitability remain unverified. Retest both channels, actual OFF interval, immediate STOP, queue cancellation, held/released startup, timeout and local/Zigbee interactions before any further use; no motor connected. No physical dual-press test or mechanical interlock bypass. The new combined host test exercises actual input sampling, short-press rejection, release bounce, both directions, 499/500 ms boundary, timeout and raw conflict. Host checks are not contact timing measurements.

## v135 operator feedback and v136 virtual position candidate

The user reports the v135 timing trial works perfectly on 2026-12-10. No individual electrical measurements or new motor approval supplied. Preserve v135 timing and behavior as a tested functional baseline (500 ms remains isolated-bench only).

v136 / 0.2.4 adds a separate compile-only virtual position profile HAVEN_B3Z_POSITION_BENCH, requiring the existing timing profile and 2 s pulse cap. New model HAVEN-B3Z-POS-TEST; read-only simulated_position (Window Covering custom attribute 0xff06, 0–100, 255 unknown). Never expose it as actual motor position. Uses separate virtual AUF 1500 ms / AB 1800 ms travel times, not real shutter settings. The pure position core supports separate validated durations, explicit endpoint reference, 0.01% internal resolution, unsigned timer wrap, estimate from commanded output-on duration only; no automatic physical reference on unknown. The bench adapter explicitly simulates an endpoint reference after a full uninterrupted virtual stroke. No persistent estimate on reset. Standard percentage command payload interpreted as 0 closed/100 open for this custom bench; actual HA/Z2M mapping will be verified separately. Intermediate targets accepted only from known stable released idle; STOP always supersedes, new remote direction/target requests while a target is active are rejected, local press still stops/cancels, conflict protection remains. The GPIO arbiter remains sole output owner. Actual position calibration, configurable per-device times and independent persistent reversals are future work. No motor-connected use or OTA yet; software test and target compilation first.

### v136 virtual position bench acceptance

After the gated OTA workflow passes, install only on the already documented single enclosed test module with motor and other loads disconnected, independent monitoring and HA automations disabled. No global OTA index. Use the new exact fingerprint converter `haven_b3z_position_bench.mjs`, not the v135 wall converter. OTA custom manufacturer 4417, image type 48000, file version 136, software 0.2.4; from installed 135. Read the read-only `simulated_position` attribute after each step; it is a simulation, not physical feedback. Endpoint 1, cluster 0x0102. UP=0x00, DOWN=0x01, STOP=0x02, percentage=0x05 (one uint8 payload interpreted by this bench as 0 closed/100 open). Use the Z2M developer console for explicit commands; no normal cover controls in the diagnostic converter.

| Test | Command / observation | Expected |
|---|---|---|
| P01 | Reboot, both released | Both relays off; position 255 (unknown) |
| P02 | Percentage 50 before reference | Denied; no relay |
| P03 | DOWN, uninterrupted 2 s pulse | DOWN only, then off; simulated 0% |
| P04 | Target 50% from 0% | UP approximately 750 ms after dead time; 50% estimate |
| P05 | Target 25% from 50% | DOWN approximately 450 ms; 25% estimate |
| P06 | Target 75%, STOP during queued period | No delayed movement; position unchanged |
| P07 | Target 75%, STOP while moving | Immediate commanded off; estimate reflects elapsed time, not target |
| P08 | New valid local press during active target | STOP, no automatic restart |
| P09 | UP then DOWN as ordinary full commands | 2 s pulse cap, 500 ms commanded off interval, no overlap |
| P10 | Restart after known position | Unknown again, no movement |
| P11 | Attempt new target while moving | Denied; original target remains active unless STOP |
| P12 | Repeat representative v135 local tests | Existing timing and debounce behavior retained |

Target pulse lengths are nominal model values; actual task-loop and contact timing must be measured independently. A completed full virtual stroke simulates the reference; it does not validate any real shutter endpoint or motor suitability. The prior 500 ms timing observation is functional only, not a confirmed motor reversal interval. No real calibration, persistent settings, or motor connection authorized. Packaging requires regression tests, legacy bench regression, formatter, target compilation, converter checks and OTA envelope/CRC verification.

## v136 operator report and v137 volatile virtual calibration

The operator reports all 12 UI position checks PASS on 2026-12-11, including reboot, both endpoint references, targets 50/25/75/0/100, local STOP, rejection without reference, and v135 local behavior. See [results](test-results/HAVEN-B3Z-v136-hardware-results.json). The UI checklist numbering is not the earlier repository P01–P12 matrix; do not claim independent electrical measurements or unreported tests.

v137 (0.2.5 / 137) introduces HAVEN_B3Z_CALIBRATION_BENCH, requiring the existing virtual position/timing/wall flags. Model HAVEN-B3Z-CAL-TEST. Keep the 2 s pulse cap, 500 ms commanded OFF interval, input debounce and shared output ownership unchanged. Configuration only, no automatic motion. Separate volatile virtual times 100–2000 ms; defaults 1500/1800 ms. Changes allowed only when ready, armed, stopped, no pending command, no conflict, both inputs confirmed released. A changed duration invalidates the estimate; identical writes do not. Manual reference closed/open/unknown allowed under the same conditions; no motion; request resets to none. Invalid or busy writes restore the applied value. Zigbee transport acknowledgement alone is not application acceptance: refresh the application result and settings. Last commanded run duration and direction available after stopping (not physical feedback). No flash persistence, motor calibration or motor connection. Earlier profiles unchanged.

### v137 isolated virtual calibration bench acceptance

Only the existing enclosed motor-disconnected test unit; no connected load, no change to physical interlock, no global OTA index. Use exact model HAVEN-B3Z-CAL-TEST and converter `haven_b3z_calibration_bench.mjs`; software 0.2.5, OTA 137 from installed 136, manufacturer 4417, image type 48000. Retain the 2 s pulse cap, 500 ms commanded OFF interval and v135 debounce. The new times are deliberately virtual and volatile, NOT actual shutter travel settings.

| Test | Procedure | Expected |
|---|---|---|
| C01 | Reboot, release both buttons | Default 1500/1800 ms, position 255, calibration result idle, outputs off |
| C02 | Set virtual_open_time_ms = 1200, refresh values/result | Applied, 1200/1800, position unknown, no output |
| C03 | Set virtual_close_time_ms = 1600, refresh | Applied, 1200/1600, no output |
| C04 | Set virtual_reference = closed, refresh | Applied, position 0, request returns to none, no output |
| C05 | Target 50% via v136 direct percentage command | UP nominal 600 ms, estimated 50%, last_run_ms approx. 600, direction opening |
| C06 | Target 25% after idle/dead time | DOWN nominal 400 ms, estimated 25%, last_run_ms approx. 400, direction closing |
| C07 | Set same open time again at released idle | Applied, position remains 25%, no output |
| C08 | Set different open time (e.g. 1400) | Applied; estimate invalidated, no output |
| C09 | Request 50% with unknown position | Denied, no output |
| C10 | Set virtual_reference = open | Applied, position 100, no output |
| C11 | Send raw out-of-range time (99 or 2001 ms) via developer console at idle | Invalid, readback unchanged; no output |
| C12 | Attempt write during motion or queued motion, if practical | Busy, readback unchanged; existing motion not altered |
| C13 | Set reference unknown at idle | Applied, position 255, no output |
| C14 | Restart | Default virtual settings restored, unknown position, outputs off |

For attribute access, endpoint 1 / closuresWindowCovering: 0xff07 and 0xff08 UINT16, 0xff09 ENUM8 (closed=1, open=2, unknown=3), 0xff0a result ENUM8, 0xff0b last run UINT32, 0xff0c direction ENUM8. Read back the applied setting and calibration_result after every write. A ZCL write acknowledgement or optimistic converter value alone is not evidence that the application accepted it. Short runs make C12 difficult manually; the software harness exercises both moving and queued states. Do not force physical contact faults. No actual motor position calibration, persistence or motor use in v137. All motor and electrical release gates remain in force.

## v137 user acceptance and v138 persistent virtual settings

All 15 UI tests C01-C15 reported PASS on 2026-12-11. Screenshots show applied configuration, 1200/1600 ms times, 600 ms opening and 400 ms closing commanded intervals. See [results](test-results/HAVEN-B3Z-v137-hardware-results.json). The UI checklist differs from the original repo matrix; invalid/busy physical tests and electrical timing remain unreported. 

v138 / 0.2.6 adds HAVEN_B3Z_SETTINGS_BENCH, requiring the calibration profile. Model HAVEN-B3Z-SET-TEST. Uses existing application NVM API and dedicated item 35 (next unused app identifier in nvm_items.h); no direct flash addresses, erase-all or network/stock metadata modification. Ten-byte versioned little-endian record with magic, flags, two times and CRC16; validate bounds and flags and compare readback before applying. Missing record uses virtual defaults (no automatic write); corrupt/read-error/write-error locks movement, explicit valid idle settings write repairs the record. An uncertain write is never treated as successfully applied; reboot may recover whichever valid record the SDK retained. No guarantee of power-loss atomicity without physical validation. No writes on position, movement, repeated unchanged stored parameters or reference requests. At first explicit settings write defaults may be saved. Both reversals independent, only accepted stopped/released/no pending; no movement on write, rearm on reversal, motor reversal invalidates position, switch reversal preserves it. Stored settings restore after reboot but position unknown; no auto-resume. 100–2000 ms virtual times and 2 s pulse cap, 500 ms commanded OFF interval, unchanged debounce. No motor-connected use or rollout. 

### v138 isolated persistent settings bench acceptance

Existing enclosed motor-disconnected test unit only; no connected load, no change to physical interlock, no global OTA index. Install exact model HAVEN-B3Z-SET-TEST with converter `haven_b3z_settings_bench.mjs`, software 0.2.6, OTA 138 from installed 137, manufacturer 4417, image type 48000. Retain the 2 s pulse cap, 500 ms commanded OFF interval and v135 debounce. Relay R1 is PD2, R2 PC3. Logical opening/closing is not physical relay identification when motor reversal is active.

| Test | Procedure | Expected |
|---|---|---|
| S01 | First boot, both released | Defaults 1500/1800 ms, normal/normal, position unknown, no output; storage defaults if no record |
| S02 | Set times 1200/1600, refresh values/result | Applied, storage stored, no output |
| S03 | Restart | Times preserved, no output, position unknown |
| S04 | Both reversal settings normal; test local AUF/AB | AUF R1; AB R2 |
| S05 | Switch reversal reversed, motor normal; local AUF/AB | AUF R2; AB R1 |
| S06 | Switch reversed, motor normal; Zigbee UP/DOWN | UP R1; DOWN R2 |
| S07 | Switch normal, motor reversed; local AUF/AB | AUF R2; AB R1 |
| S08 | Switch normal, motor reversed; Zigbee UP/DOWN | UP R2; DOWN R1 |
| S09 | Both reversed; local AUF/AB | AUF R1; AB R2 |
| S10 | Both reversed; restart and readback | Both flags and times preserved, no output, position unknown |
| S11 | Reference closed, target 50% via v136 command | Logical opening, R2, nominal 600 ms, estimated 50% |
| S12 | At idle change switch reversal only | Position stays known, no output |
| S13 | At idle change motor reversal only | Position becomes unknown, no output |
| S14 | Restore normal/normal; restart | Both flags normal, times preserved, no auto motion |
| S15 | Repeat STOP, fast reversal and held button startup tests | No spontaneous motion or overlap; v135 behavior |

Wait at least 3 seconds after an ordinary pulse before testing the next command. Use independent output monitoring already established to identify R1/R2, do not infer physical relay identity from logical direction readback. Read back settings and calibration_result after every write; wait for released inputs and idle before a new command. A write during motion or queued motion is rejected by application (busy); tests cover this and invalid values in host harness. Do not intentionally corrupt actual flash or interrupt a write on live hardware. Mock tests cover CRC, failed reads/writes, readback mismatch and no-motion lockout; actual power-loss atomicity and real flash behavior are not independently validated. If storage fault occurs, stop testing and report; do not connect motor. Position is never persisted. No real travel time calibration or motor-connected release. 

## v138 user acceptance and v139 standard cover UI candidate

All fifteen S01–S15 UI checks reported PASS by the operator on 2026-12-11. See [results](test-results/HAVEN-B3Z-v138-hardware-results.json). No new time-resolved electrical measurements or destructive NVM tests reported. v139 / 0.2.7 adds a distinct HAVEN_B3Z_UI_BENCH profile, model HAVEN-B3Z-UI-TEST, requiring the settings bench. Standard read-only currentPositionLiftPercentage (0x0008) uses ZCL 0=open/100=closed, 255 unknown. Standard GoToLiftPercentage payload uses the same convention, unlike v136–v138 custom direct commands. The converter presents HA/Z2M 0=closed/100=open, exposes cover state and position plus position_known, sends no optimistic target state, rejects invalid values, binds/configures position reporting and reads on start/announce. Unknown maps to null in converter output, not 255%; actual frontend and HA unknown handling and reporting still require integration validation. Old diagnostic raw simulated position attribute remains read-only but is not exposed by the UI converter. Existing settings record, timing, 2 s pulse cap, arbiter and all previous build profiles remain unchanged. No connected motor, no physical position claims, no production release. 

### v139 isolated UI integration acceptance

Use only the existing enclosed motor-disconnected test unit; no connected load, no change to physical interlock, no global OTA index. Install exact model HAVEN-B3Z-UI-TEST with converter haven_b3z_ui_bench.mjs, software 0.2.7, OTA 139 from installed 138, manufacturer 4417, image type 48000. Existing NVM record retained. Reconfigure device in Zigbee2MQTT after converter installation; endpoint 1 must bind closuresWindowCovering and configure currentPositionLiftPercentage reporting. Do not enable movement automations. If integration fails, STOP and report rather than relying on displayed state. Note: direct ZCL percentage payload is now closing percentage, unlike earlier profiles. Use ordinary UI slider (opening percentage) for these tests.

| Test | Procedure | Expected |
|---|---|---|
| U01 | OTA/interview/converter/reconfigure | Cover state and position exposed, settings read back |
| U02 | Reboot/read position before reference | position_known false, no numeric 255 or fabricated endpoint, no output |
| U03 | UI CLOSE, wait for full virtual pulse | R2 only (normal/normal), estimated 0%, known |
| U04 | UI OPEN, wait | R1 only, estimated 100% |
| U05 | UI position 25 from 100 | Closing, nominal 1200 ms at 1600 ms configured, final 25 |
| U06 | UI position 75 from 25 | Opening, nominal 600 ms at 1200 ms configured, final 75 |
| U07 | UI STOP during motion | Movement ends, reported estimate not requested target |
| U08 | Wall switch full pulse, no manual refresh | Position eventually updates via report; note latency |
| U09 | Wall switch STOP during target | Stops, no restart, report final estimate |
| U10 | Set virtual_reference unknown; then intermediate target | position_known false, target rejected, no output |
| U11 | Reboot after known position | Settings retained, unknown position after read/announce, no auto motion |
| U12 | Home Assistant discovery | One cover entity, correct open/close/stop and position conventions; unknown handling checked separately |
| U13 | Reverse switch only, test UI commands | UI mapping unchanged, local mapping swapped |
| U14 | Restore normal/normal | No spontaneous motion; previous configuration/STOP behavior retained |

Allow at least 3 seconds between ordinary commands. Verify actual relay behavior using established independent output monitoring. Reporting cadence is configured for minimum 1 s and maximum 30 s; fast virtual runs can complete between reports. Do not expect every intermediate percentage. Unknown maps to null in converter output and false position_known; do not claim HA or retained MQTT cache actually clears until tested. The converter sends no optimistic state on commands. Actual HA discovery, report delivery, UI state, and unknown display are integration tests, not host-test results. Motor timing and electrical validation remain separate prerequisites. No production authorization.
