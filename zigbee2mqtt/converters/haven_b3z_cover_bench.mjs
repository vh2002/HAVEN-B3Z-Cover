// Motor-disconnected bench only. No HA cover entity or relay set handler.
// State reports describe firmware commands, not measured relay contacts.
import {enumLookup} from "zigbee-herdsman-converters/lib/modernExtend";

export default {
    fingerprint: [{modelID: "HAVEN-B3Z-COVER-TEST", manufacturerName: "aaifmpuq"}],
    model: "HAVEN-B3Z-COVER-TEST",
    vendor: "HAVEN",
    description: "Isolated B3Z relay bench test; no connected motor",
    ota: true,
    extend: [
        enumLookup({
            name: "bench_commanded_motion",
            cluster: "closuresWindowCovering",
            attribute: {ID: 0xff00, type: 0x30},
            access: "STATE_GET",
            lookup: {stopped: 0, opening: 1, closing: 2},
            entityCategory: "diagnostic",
            description: "Commanded firmware motion only, not relay contact feedback",
        }),
    ],
};
