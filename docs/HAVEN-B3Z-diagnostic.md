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
