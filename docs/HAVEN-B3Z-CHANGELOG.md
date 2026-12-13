# HAVEN B3Z Cover v1.0.0 (build 144)

First stable-version software package, based on the v143 RC3 control code. Direct stock conversion and reference-and-target behavior reported successful by the project operator. CI for RC3: 16/16 success. Final build still requires a device smoke test and verification of stock conversion OTA metadata before publishing this draft.

- Native Zigbee cover and Home Assistant support.
- Separate opening/closing times, persistent settings, independently reversible inputs and outputs.
- No motion on reboot; demand-driven upper reference and completion of the original target.
- Clean converter with opt-in online OTA capability.
- Two OTA wrappers for the same application.
- **After initial OTA conversion, enable Permit join briefly** so Zigbee2MQTT can recognize the new device.

See INSTALLATION.md and checksums. The stock conversion file is manual-only. No energy metering, absolute position feedback or last-position persistence. Independently verified electrical motor suitability is not established. This is unofficial modified firmware; not an approval to use B3Z as a motor controller. Keep license and upstream credits.
