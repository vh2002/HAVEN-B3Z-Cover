# HAVEN B3Z Cover — Installation and operation

Independent community firmware based on [tuya-zigbee-switch](https://github.com/romasku/tuya-zigbee-switch). Not a NOUS product or a certified motor controller. Use only matching hardware and a suitable motor-rated output arrangement with independent electrical protection. The B3Z is sold as a two-channel switch, not as the B4Z curtain controller. Software interlocking is not a substitute for electrical interlocking. Modification can void warranty or render the device unrecoverable. Do not work on live mains. Qualification uses isolated, disconnected-load equipment.

## Compatibility and versions

The tested stock fingerprint is TS0002 / _TZ3000_aaifmpuq, Telink OTA manufacturer 4417, image type 54179, hardware version 1 and application version 130 (stock display 2.0.2 observed by operator on the second unit; exact numeric metadata for that second unit is not independently captured). Other revisions and B4Z are not supported by this evidence. Stop if identifiers differ. Custom identity: HAVEN-B3Z-COVER / aaifmpuq, build 144 / 1.0.0. The v143 RC3 code is unchanged for the control core.

## Choose the correct download

| File | Purpose |
| --- | --- |
| HAVEN-B3Z-COVER-v1.0.0-STOCK.zigbee | Initial conversion from matching original firmware |
| HAVEN-B3Z-COVER-v1.0.0-UPDATE.zigbee | Update from an existing HAVEN cover firmware |
| haven_b3z_cover.mjs | Standalone Zigbee2MQTT external converter |
| haven-ota-index.json | Opt-in online updates for already converted HAVEN devices |
| SHA256SUMS / SHA512SUMS | Verify integrity |
| OTA-HEADERS.json | Exact image metadata and payload checks |

The two OTA files contain identical applications but different OTA headers: stock 4417/54179/0xffffffff, custom 4417/48000/144. Never interchange them or use a stock-conversion image as an ordinary update.

## First installation

1. Confirm the exact supported fingerprint and OTA metadata on an isolated spare with loads disconnected; arrange recovery and back up Zigbee2MQTT. A coordinator backup is not a device flash backup. Stock rollback over OTA is not established.
2. Install the supplied converter in the Zigbee2MQTT external_converters directory (only one matching HAVEN definition). Enable external converters if required and restart Zigbee2MQTT. Retain the original B3Z definition for unconverted switches.
3. Verify the selected release and checksum. Select the stock conversion file for that single matching unit via the OTA file upload feature. Do not globally offer this file to all B3Z devices.
4. **IMPORTANT: Wait until the OTA update has finished completely, then enable Permit join (Allow new devices to join) in Zigbee2MQTT.** The converted unit may need to rejoin to be discovered with its new identity.
5. **Power cycle the module once.** After a stock-to-custom conversion, Zigbee2MQTT may show the device as offline. With Permit join enabled and the isolated test setup secured, switch off the module's supply using the appropriate disconnect, then restore it. Never interrupt an active OTA transfer or flash operation. Wait for the module to rejoin, then close Permit join. This recovery sequence was confirmed by the maintainer.
6. Re-interview and reconfigure if needed. Confirm HAVEN-B3Z-COVER / aaifmpuq and firmware 1.0.0 / build 144.
7. Verify all loads remain off and the new device is uncommissioned. Verify settings, position reporting, local controls and aborts in an isolated setup. Do not assume compatibility from a successful flash.

## Existing HAVEN update

Back up settings, replace the external converter, and select the UPDATE file for a matching device. Re-interview/reconfigure if necessary and allow join briefly if it fails to rejoin. NVM travel settings remain compatible; position is unknown on restart. Check the version and complete the same isolated functional smoke test. Never force updates solely because the UI has a stale version.

## Configuration and operation

Opening time: measured complete travel to the upper motor end position. Closing time: travel from that point to the desired closed position. Maximum run time: strictly greater than both, within the permitted hardware/motor limits. The range in this implementation is 0.1–180 s; that is a software range, not a hardware rating. Switch reversal swaps local button directions; motor reversal swaps logical output direction independently. Apply settings while stopped with buttons released, then verify configuration_result=applied, commissioned=yes, settings_storage=stored, settings_pending=no and no faults. Reference position is an optional manual confirmation of an observed endpoint. It never starts motion by itself.

100% = open; 0% = desired closed position. After restart the firmware makes no autonomous movement. The first accepted travel command when position is unknown is intended to perform a timed upper reference and then the original target, with the existing 1 s inter-command delay. STOP cancels the entire pending sequence. During a busy sequence later target requests do not replace the first. A local held button prevents the queued second leg until released. This behavior was tested in software and reported working by the operator. End position is inferred from elapsed time, not measured; no power monitoring or absolute feedback is included. Ensure reliable upper end cutoff and appropriate motor/output hardware. Do not use timed lower reference as a substitute for mechanical limit adjustment. Last position is not persisted; settings are persisted.

## Optional online updates

To opt in to online HAVEN updates, add this URL to the existing OTA section in Zigbee2MQTT's configuration.yaml, restart Zigbee2MQTT, then check for updates manually in the OTA tab. The final external converter from the release must be installed first (OTA support is enabled in that converter):

```yaml
ota:
  zigbee_ota_override_index_location: https://github.com/vh2002/HAVEN-B3Z-Cover/releases/latest/download/haven-ota-index.json
  disable_automatic_update_check: true
```

The latter setting is optional and global; manual checks remain possible. Prefer manual checks and update one isolated device at a time. The index contains only the HAVEN custom image, scoped to HAVEN-B3Z-COVER / aaifmpuq and known custom versions; it deliberately excludes the stock conversion image. Future releases must generate a new index with the correct filename, version, SHA512 and exact asset URL. This is not the official Zigbee2MQTT update repository. The first end-to-end online update from RC3 to build 144 is pending practical verification. Do not force an update if matching fails; collect the current OTA metadata. See [Zigbee2MQTT OTA guide](https://www.zigbee2mqtt.io/guide/usage/ota_updates.html).

## Optional device picture

Open the device in the Zigbee2MQTT frontend, select Settings (the device's own settings, not the global settings), locate Icon, enter the image URL and save. Alternatively set the per-device icon in configuration.yaml. A local image must be in device_icons/ next to configuration.yaml. Example using the existing B3Z picture:

```yaml
devices:
  '0xYOUR_DEVICE_IEEE':
    friendly_name: 'My shutter'
    icon: https://www.zigbee2mqtt.io/images/devices/B3Z.png
```

Use a real IEEE address and merge with existing settings. You can also supply your own authorized B3Z photo or shutter graphic. A B4Z picture may be visually similar but misidentifies the hardware. This setting is independent of firmware. See [device options](https://www.zigbee2mqtt.io/guide/configuration/devices-groups.html#generic-device-options).

## Troubleshooting

**Device offline after stock conversion:** Once OTA completion is confirmed, enable Permit join and power cycle the module as described in First installation. Wait for it to rejoin before closing Permit join. Never power cycle while OTA or flash operations are still in progress.

If old switch entities remain, re-interview, reconfigure and remove obsolete MQTT discovery entities only after verifying the new cover. If firmware does not start, do not repeatedly force flashing; use the qualified recovery plan. Do not clear faults without determining their cause.
