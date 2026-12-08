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
