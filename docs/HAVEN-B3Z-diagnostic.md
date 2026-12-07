# HAVEN B3Z diagnostic port

**Experimental, not flashable.** No motor or other load may be connected during experimental firmware testing. Do not enable the build or distribute OTA images until the gates below are met.

## Observed stock device
- TS0002 / `_TZ3000_aaifmpuq`, hardware version 1, application version 130.
- OTA manufacturer 4417, image type 54179. Telink TLSR8258 is a candidate, not independently confirmed.
- Older stock OTA `oem_tl8258_zg_breaker_OTA_1.0.10.bin` contains GPIO parameter names but no verified device-specific assignments.

## Source findings
- `src/device_config/config_parser.c` supports zero configured peripherals with endpoint 1 retained.
- `src/telink/main.c` calls `ensure_correct_ota_scheme()` before `app_init()`. The migration may erase destination sectors, relocate firmware and invalidate old boot markers. A pin-free default does not establish that physical outputs remain off during platform initialization.
- `src/device_config/config_nv.c` reads custom NVM before selecting the default configuration; a diagnostic build needs to explicitly ignore untrusted stored configuration.
- `src/device_config/nvm_migrations.c` and `src/app.c` may write NVM during startup. The original Tuya configuration location, flash geometry and retention are unknown.

## Release gates
1. Establish exact MCU/flash geometry and stock configuration location using public documentation or verified matching device evidence. Do not assume the stock OTA contains factory configuration.
2. Review migration and SDK initialization writes, preserving configuration before any destructive operation. Do not expose credentials, network keys or arbitrary memory over Zigbee; only report validated GPIO fields.
3. Force a diagnostic configuration with no outputs and no writable pin configuration; review early GPIO initialization and reset behavior.
4. Build and verify a single-target image offline; inspect the OTA header and verify size constraints. Do not enable global OTA overrides for installed units.
5. Test only a disconnected-load module, with a recovery plan. OTA recovery is not guaranteed.
6. Confirm GPIO mapping and electrical polarity before implementing cover control. Validate break-before-make timing, restart, simultaneous commands, local inputs and offline behavior against motor requirements. Use independently interlocked hardware if safe operation cannot be established.

The database entry is intentionally disabled (`build: no`). No binary has been built or tested.

## Candidate factory sector and offline parser

The upstream `helper_scripts/extract_pinout_from_telink_fw.py` reads `0xF8000:0xF9000` from full stock dumps. This is a candidate only for confirmed 1 MiB geometry, not a B3Z-specific proof. Four 1 MiB reference dumps in `bin/_factory/telink` were checked: Girier TS0002 and AVATTO TS0003 have plain-text configuration records at 0xF800A. Girier TS130F and Tuya Novato TS000F 2-gang have no comparable plaintext record in that sector, or numeric relay pin strings elsewhere in the checked dump. The Girier switch record supplies relay pin numbers 12 and 11, and input aliases i_bt1=5, i_bt2=4. These are NOT B3Z pin assignments.

`experiments/tuya_gpio_probe.c` is an isolated parser for the known unquoted, comma-separated Tuya record format. It takes an already acquired 4 KiB sector and returns only a fixed numeric GPIO-field allowlist. It rejects missing/ambiguous two-channel records and duplicate recognized keys. It does not validate the factory CRC, prove authenticity, infer electrical polarity, access flash or drive pins. It is not linked into firmware.

Host self-test:
```sh
cc -std=c99 -Wall -Wextra -Werror -DTUYA_GPIO_SELFTEST experiments/tuya_gpio_probe.c -o /tmp/tuya_gpio_probe
/tmp/tuya_gpio_probe
```

The host self-test was compiled and executed successfully on a copy of the source, whose Git blob hash matched the committed file. This is not a Telink target build. Next gate: verify B3Z flash geometry and candidate-sector retention before introducing any target flash access. Keep the device entry disabled.

## Capacity-guarded probe and compile-only integration

Telink Zigbee SDK V3.7.2.0 `platform/chip_8258/flash.h` and `flash.c` provide `flash_read_raw_mid()` (JEDEC ID) and `flash_read_page()`. The capacity byte 0x14 denotes 1 MiB. `experiments/tuya_gpio_probe_telink.c` only reads 0xF8000–0xF8FFF for this capacity. It returns an allowlisted snapshot; no raw flash data is published. Host tests passed in [run 47942729734](https://github.com/vh2002/HAVEN-B3Z-Cover/actions/runs/47942729734), including both new pytest cases (234 tests total).

Opt-in `HAVEN_B3Z_DIAG=1` Telink build:
- Forces pin-free configuration, ignoring stored GPIO configuration.
- Disables writable Basic attributes and skips application NVM migration and device type change on startup.
- Adds read-only Basic attributes on endpoint 1: 0xFF10 (flash bytes, uint32), 0xFF11 (status, uint8), 0xFF12 (38-character hex string, two characters per field; -- means missing; order in parser enum).
- Status 0=record candidate, 1=unsupported flash, 2=not found, 3=ambiguous, 4=bad input.
- The upstream SDK still initializes GPIO hardware, uses NVM and may modify flash. The upstream OTA relocation logic remains active. Safe relay electrical state and factory-sector retention have NOT been established.
- The compile-only workflow installs the existing pinned SDK/toolchain, checks host tests, builds the target without OTA packaging and discards generated output. No diagnostic OTA file is authorized; build:no remains.
- The source integration and target build have not yet been validated. Some intermediate commits failed formatting checks. The host test success does not imply target success.

## 2026-12-08: verified stock payload match and factory record integrity

The 315,924-byte payload of Koenkk/zigbee-OTA `oem_tl8258_zg_breaker_OTA_1.0.10.bin` (Git blob 98637482f2dd26ccde17b764279df5b73e9e8d59, file offset 62) matches **every byte** of `bin/_factory/telink/MODULE_GIRIER_TS0002.bin` (Git blob 8a88a798956d4f62a6dc913c54319c6c346fbd11) starting at 0x8000. The reference dump is 1 MiB and has valid KNLT markers at 0x0000 (size 27,148) and 0x8000 (size 315,924). This establishes the older firmware family's bootloader layout in that reference, NOT the installed B3Z version 130 or its pin mapping.

Both the Girier TS0002 and AVATTO TS0003 reference records at 0xF8000 have a little-endian 0xDEADBEEF magic, uint32 CRC32 (standard IEEE), uint16 record length, and the ASCII record starting at 0xF800A. Verified lengths/checksums: 342/0x72809FC1 and 346/0xAE04EE17 respectively. The diagnostic now requires this envelope and CRC before returning a candidate. CRC does not authenticate device identity. Unknown layouts return no usable mapping.

The offline helper `helper_scripts/decode_haven_diag.py` decodes the three Basic attributes into a limited field list, without generating a relay configuration. The latest GPIO assignments still require actual B3Z evidence and electrical validation. No connected-motor test is approved.

Previous compile/OTA validation passed in run 47944808942; 237 host simulation tests passed in run 47944889887, with formatting checks still failing. These results precede the new strict factory parser. OTA packaging uses a temporary custom image type only; production device entry remains disabled. The small-slot migration guard rejects overlap, but unsupported layout can lead to boot loops and no OTA recovery.

## 2026-12-08: migration staging and mock tests

The experimental migration code checks the raw JEDEC capacity byte before any write or erase and rejects capacities other than 1 MiB. It additionally retains an erased destination boot marker until all copied pages have passed readback verification. Old markers are invalidated only after the destination marker is confirmed. This reduces partial-copy exposure but is not a guarantee of power-fail recovery or correct boot selection on a physical device.

The new test `tests/test_haven_migration.py` compiles the actual migration C routine with mocked NOR-flash operations. It starts with the real Girier reference dump and substitutes a synthetic diagnostic application at 0x8000. It verifies successful copy, exact retention of the 0xF8000 factory sector, rejection of 512 KiB and overlapping small-slot migrations without writes, and retention of the source marker on an injected readback failure. All 238 host tests passed in [run 47946235868](https://github.com/vh2002/HAVEN-B3Z-Cover/actions/runs/47946235868). Six source files still failed formatting checks. The target compile and custom OTA envelope verification passed in [run 47946134366](https://github.com/vh2002/HAVEN-B3Z-Cover/actions/runs/47946134366), raw binary 183,533 bytes.

The upstream `board.mk` uses the stock manufacturer and image type and outer file version 0xFFFFFFFF for its from-Tuya conversion envelope, distinct from the embedded custom firmware identity. The compile-only CI now additionally checks that envelope for this target and deletes it immediately. This is a format check only; it does not establish that the currently installed B3Z will accept or execute it. No OTA artifact is published or indexed.

Remaining blockers are actual B3Z hardware/flash layout, initial OTA download/bootloader behaviour, GPIO electrical states during reset, possible Zigbee network/NVM incompatibility, and motor-disconnected bench testing. The capacity guard executes only after a new firmware begins running; it cannot protect against the original bootloader's initial OTA writes. Do not treat the mock as hardware validation.
