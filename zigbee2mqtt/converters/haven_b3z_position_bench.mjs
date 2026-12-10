// HAVEN input-only probe firmware v133. Never matches stock or relay bench devices.
// Read-only state/get properties. No set handlers, relay controls, or OTA override.
import {numeric, text, enumLookup} from "zigbee-herdsman-converters/lib/modernExtend";

export default {
    fingerprint: [{modelID: "HAVEN-B3Z-POS-TEST", manufacturerName: "aaifmpuq"}],
    model: "HAVEN-B3Z-POS-TEST",
    vendor: "HAVEN",
    ota: true, // Enables explicit per-device OTA checks; no custom index or scheduled update.
    description: "Experimental virtual position bench (no connected motor, no physical position)",
    extend: [
        numeric({
            name: "flash_size",
            cluster: "genBasic",
            attribute: {ID: 0xff10, type: 0x23},
            access: "STATE_GET",
            unit: "B",
            entityCategory: "diagnostic",
            description: "Detected flash capacity in bytes",
        }),
        enumLookup({
            name: "factory_config_status",
            cluster: "genBasic",
            attribute: {ID: 0xff11, type: 0x20},
            access: "STATE_GET",
            lookup: {crc_valid_candidate: 0, unsupported_flash: 1, not_found: 2,
                ambiguous: 3, invalid_record: 4, not_initialized: 255},
            entityCategory: "diagnostic",
            description: "Factory configuration probe result; not verified pin mapping",
        }),
        text({
            name: "gpio_snapshot",
            cluster: "genBasic",
            attribute: {ID: 0xff12, type: 0x42},
            access: "STATE_GET",
            entityCategory: "diagnostic",
            description: "Allowlisted hexadecimal GPIO metadata, -- denotes absent fields",
        }),
        enumLookup({
            name: "input_levels",
            cluster: "genBasic",
            attribute: {ID: 0xff13, type: 0x20},
            access: "STATE_GET",
            lookup: {both_low: 0, s1_high: 1, s2_high: 2, both_high: 3, unavailable: 255},
            entityCategory: "diagnostic",
            description: "Stable raw GPIO levels; HIGH does not imply a pressed switch",
        }),
        numeric({
            name: "s1_edges",
            cluster: "genBasic",
            attribute: {ID: 0xff14, type: 0x23},
            access: "STATE_GET",
            entityCategory: "diagnostic",
            description: "PC2 stable transitions since boot",
        }),
        numeric({
            name: "s2_edges",
            cluster: "genBasic",
            attribute: {ID: 0xff15, type: 0x23},
            access: "STATE_GET",
            entityCategory: "diagnostic",
            description: "PB5 stable transitions since boot",
        }),
        enumLookup({
            name: "bench_commanded_motion",
            cluster: "closuresWindowCovering",
            attribute: {ID: 0xff00, type: 0x30},
            access: "STATE_GET",
            lookup: {stopped: 0, opening: 1, closing: 2},
            entityCategory: "diagnostic",
            description: "Commanded firmware motion only, not relay contact feedback",
        }),
        numeric({
            name: "simulated_position",
            cluster: "closuresWindowCovering",
            attribute: {ID: 0xff06, type: 0x20},
            access: "STATE_GET",
            unit: "%",
            entityCategory: "diagnostic",
            description: "Virtual elapsed-time position 0–100; 255 means unknown. Not physical position.",
        }),
    ],
};
