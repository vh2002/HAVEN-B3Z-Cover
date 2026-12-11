// v139 isolated cover UI bench; never matches stock or earlier builds.
// Configuration writes do not drive relays. Always verify application result and readback.
import {numeric, text, enumLookup} from "zigbee-herdsman-converters/lib/modernExtend";
import {presets as e, access} from "zigbee-herdsman-converters/lib/exposes";

const cluster = "closuresWindowCovering";
const attribute = "currentPositionLiftPercentage";
const coverFrom = {
    cluster,
    type: ["attributeReport", "readResponse"],
    convert: (_model, msg) => {
        if (msg.endpoint.ID !== 1 || msg.data[attribute] === undefined) return;
        const raw = msg.data[attribute];
        if (!Number.isInteger(raw) || raw < 0 || raw > 100)
            return {position: null, state: null, position_known: false};
        return {position: 100 - raw, state: raw === 100 ? "CLOSE" : "OPEN", position_known: true};
    },
};
const coverTo = {
    key: ["state", "position"],
    convertSet: async (entity, key, value) => {
        if (entity.ID !== 1) throw new Error("HAVEN bench accepts endpoint 1 only");
        if (key === "position") {
            if (!Number.isInteger(value) || value < 0 || value > 100)
                throw new Error("Position must be an integer from 0 to 100");
            await entity.command(cluster, "goToLiftPercentage", {percentageliftvalue: 100 - value},
                {disableDefaultResponse: false});
        } else if (key === "state") {
            const command = {OPEN:"upOpen", CLOSE:"downClose", STOP:"stop"}[String(value).toUpperCase()];
            if (!["upOpen","downClose","stop"].includes(command)) throw new Error("Invalid cover state");
            await entity.command(cluster, command, {}, {disableDefaultResponse: false});
        } else {
            throw new Error("Unsupported cover property");
        }
        // Never publish the requested target as actual position.
    },
    convertGet: async (entity) => {
        if (entity.ID !== 1) throw new Error("HAVEN bench accepts endpoint 1 only");
        await entity.read(cluster, [attribute]);
    },
};

export default {
    fingerprint: [{modelID: "HAVEN-B3Z-UI-TEST", manufacturerName: "aaifmpuq"}],
    model: "HAVEN-B3Z-UI-TEST",
    vendor: "HAVEN",
    ota: true, // Enables explicit per-device OTA checks; no custom index or scheduled update.
    description: "Experimental cover UI bench (virtual position, no connected motor)",
    exposes: [e.cover_position(), e.binary("position_known", access.STATE, true, false)
        .withCategory("diagnostic").withDescription("Whether virtual position is known")],
    fromZigbee: [coverFrom],
    toZigbee: [coverTo],
    configure: async (device, coordinatorEndpoint) => {
        const ep = device.getEndpoint(1);
        await ep.bind(cluster, coordinatorEndpoint);
        await ep.configureReporting(cluster, [{
            attribute, minimumReportInterval: 1, maximumReportInterval: 30, reportableChange: 1,
        }]);
        await ep.read(cluster, [attribute]);
    },
    onEvent: async (event) => {
        if (event.type === "deviceAnnounce" || event.type === "start")
            await event.data.device.getEndpoint(1).read(cluster, [attribute]);
    },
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
            name: "virtual_open_time_ms",
            cluster: "closuresWindowCovering",
            attribute: {ID: 0xff07, type: 0x21},
            access: "ALL",
            valueMin: 100, valueMax: 2000, valueStep: 1,
            unit: "ms", entityCategory: "config",
            description: "Persistent virtual opening time; change only when stopped and released",
        }),
        numeric({
            name: "virtual_close_time_ms",
            cluster: "closuresWindowCovering",
            attribute: {ID: 0xff08, type: 0x21},
            access: "ALL",
            valueMin: 100, valueMax: 2000, valueStep: 1,
            unit: "ms", entityCategory: "config",
            description: "Persistent virtual closing time; change only when stopped and released",
        }),
        enumLookup({
            name: "virtual_reference",
            cluster: "closuresWindowCovering",
            attribute: {ID: 0xff09, type: 0x30},
            access: "ALL",
            lookup: {none: 0, closed: 1, open: 2, unknown: 3},
            entityCategory: "config",
            description: "One-shot virtual reference request; resets to none; no relay movement",
        }),
        enumLookup({
            name: "calibration_result",
            cluster: "closuresWindowCovering",
            attribute: {ID: 0xff0a, type: 0x30},
            access: "STATE_GET",
            lookup: {idle: 0, applied: 1, busy: 2, invalid: 3, storage_error: 4},
            entityCategory: "diagnostic",
            description: "Application-level result of last configuration write; refresh to verify",
        }),
        numeric({
            name: "last_run_ms",
            cluster: "closuresWindowCovering",
            attribute: {ID: 0xff0b, type: 0x23},
            access: "STATE_GET",
            unit: "ms", entityCategory: "diagnostic",
            description: "Last commanded relay-on interval, not contact or motor feedback",
        }),
        enumLookup({
            name: "last_run_direction",
            cluster: "closuresWindowCovering",
            attribute: {ID: 0xff0c, type: 0x30},
            access: "STATE_GET",
            lookup: {none: 0, opening: 1, closing: 2},
            entityCategory: "diagnostic",
            description: "Logical direction of last completed or interrupted relay pulse",
        }),
        enumLookup({
            name: "switch_reversal",
            cluster: "closuresWindowCovering",
            attribute: {ID: 0xff0d, type: 0x30},
            access: "ALL",
            lookup: {normal: 0, reversed: 1},
            entityCategory: "config",
            description: "Swap physical wall buttons only; saved across reboot",
        }),
        enumLookup({
            name: "motor_reversal",
            cluster: "closuresWindowCovering",
            attribute: {ID: 0xff0e, type: 0x30},
            access: "ALL",
            lookup: {normal: 0, reversed: 1},
            entityCategory: "config",
            description: "Swap relay outputs for logical movement; saved across reboot",
        }),
        enumLookup({
            name: "settings_storage",
            cluster: "closuresWindowCovering",
            attribute: {ID: 0xff0f, type: 0x30},
            access: "STATE_GET",
            lookup: {defaults: 0, stored: 1, fault: 2},
            entityCategory: "diagnostic",
            description: "Configuration storage status; fault blocks movement",
        }),
    ],
};
