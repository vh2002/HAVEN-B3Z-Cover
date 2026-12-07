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
