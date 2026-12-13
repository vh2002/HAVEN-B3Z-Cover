// HAVEN B3Z Cover: time-based cover control for the NOUS B3Z. Custom OTA source is opt-in.
// Configuration writes do not drive relays. Always verify application result and readback.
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
        if (entity.ID !== 1) throw new Error("HAVEN Cover accepts endpoint 1 only");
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
        if (entity.ID !== 1) throw new Error("HAVEN Cover accepts endpoint 1 only");
        await entity.read(cluster, [attribute]);
    },
};

// Explicit applied vs staged values. No optimistic state on writes.
// Seconds in the UI, integer milliseconds on the wire.
const fields = [
    {name:"opening_time", id:0xff20, type:0x23, seconds:true, writable:true},
    {name:"closing_time", id:0xff21, type:0x23, seconds:true, writable:true},
    {name:"maximum_run_time", id:0xff22, type:0x23, seconds:true, writable:true},
    {name:"switch_reversal", id:0xff23, type:0x30, lookup:{normal:0,reversed:1}, writable:true},
    {name:"motor_reversal", id:0xff24, type:0x30, lookup:{normal:0,reversed:1}, writable:true},
    {name:"apply_settings", id:0xff25, type:0x30, lookup:{none:0,apply:1}, writable:true, trigger:true},
    {name:"reference_position", id:0xff26, type:0x30, lookup:{none:0,closed:1,open:2,unknown:3}, writable:true, trigger:true},
    {name:"configuration_result", id:0xff27, type:0x30, lookup:{idle:0,applied:1,busy:2,invalid:3,storage_error:4}},
    {name:"simulated_output", id:0xff28, type:0x20, lookup:{off:0,relay_1:1,relay_2:2}},
    {name:"commissioned", id:0xff29, type:0x20, lookup:{no:0,yes:1}},
    {name:"runtime_fault", id:0xff2a, type:0x20, lookup:{no:0,yes:1}},
    {name:"settings_storage", id:0xff2b, type:0x30, lookup:{empty:0,stored:1,fault:2}},
    {name:"applied_opening_time", id:0xff2c, type:0x23, seconds:true},
    {name:"applied_closing_time", id:0xff2d, type:0x23, seconds:true},
    {name:"applied_maximum_run_time", id:0xff2e, type:0x23, seconds:true},
    {name:"applied_switch_reversal", id:0xff2f, type:0x30, lookup:{normal:0,reversed:1,unknown:255}},
    {name:"applied_motor_reversal", id:0xff30, type:0x30, lookup:{normal:0,reversed:1,unknown:255}},
    {name:"settings_pending", id:0xff31, type:0x20, lookup:{no:0,yes:1}},
    {name:"last_run_time", id:0xff32, type:0x23, seconds:true, diagnosticTime:true},
    {name:"last_run_direction", id:0xff33, type:0x30, lookup:{none:0,opening:1,closing:2}},
    {name:"output_fault", id:0xff34, type:0x20, lookup:{no:0,yes:1}},
];
const expose = f => {
    const mode = f.writable ? access.ALL : access.STATE_GET;
    const desc = f.diagnosticTime ? "Last simulated commanded-on duration, not endpoint or motor feedback." : f.seconds ? (f.writable ? "Staged simulation time; apply explicitly. Zero is unconfigured." :
        "Applied simulation time; zero is unconfigured.") :
        f.name==="reference_position" ? "Explicit reference or invalidation at idle; never moves the output." :
        f.trigger ? "One-shot simulation request; verify result and applied readback." :
        f.writable ? "Staged simulation setting; apply explicitly." : "Simulation diagnostic, not physical feedback.";
    return (f.seconds ? e.numeric(f.name,mode).withUnit("s").withValueMin(0).withValueMax(f.diagnosticTime?4294967.295:180).withValueStep(0.1) :
        e.enum(f.name,mode,Object.keys(f.lookup))).withCategory(f.writable?"config":"diagnostic").withDescription(desc);
};
const configFrom = {
    cluster, type:["attributeReport","readResponse"],
    convert: (_model,msg) => {
        if(msg.endpoint.ID!==1)return;
        const out={};
        for(const f of fields){
            const raw=msg.data[f.id];
            if(raw===undefined)continue;
            if(f.seconds){
                if(Number.isInteger(raw)&&raw>=0&&raw<=(f.diagnosticTime?0xffffffff:180000))out[f.name]=raw/1000;
            }else{
                const match=Object.entries(f.lookup).find(([,v])=>v===raw);
                if(match)out[f.name]=match[0];
            }
        }
        return out;
    },
};
const configTo = {
    key:fields.map(f=>f.name),
    convertSet:async(entity,key,value)=>{
        if(entity.ID!==1)throw new Error("Endpoint 1 only");
        const f=fields.find(f=>f.name===key);
        if(!f?.writable)throw new Error("Not writable");
        let raw;
        if(f.seconds){
            if(typeof value!=="number"||!Number.isFinite(value)||value<0.1||value>180)
                throw new Error("Time must be from 0.1 to 180 seconds");
            raw=Math.round(value*1000);
            if(Math.abs(value*1000-raw)>1e-6)throw new Error("Use at most three decimal places");
        }else{
            if(typeof value!=="string"||!Object.hasOwn(f.lookup,value)||(f.trigger&&value==="none"))
                throw new Error("Invalid configuration value");
            raw=f.lookup[value];
        }
        await entity.write(cluster,{[f.id]:{value:raw,type:f.type}},{disableDefaultResponse:false});
        // Read actual application result, never substitute the requested value.
        if(f.trigger){
            await entity.read(cluster,[f.id,0xff27,0xff29,0xff2a,0xff2b,0xff31]);
            await entity.read(cluster,[0xff2c,0xff2d,0xff2e,0xff2f,0xff30]);
            await entity.read(cluster,[attribute]);
        }else{
            await entity.read(cluster,[f.id,0xff31]);
        }
    },
    convertGet:async(entity,key)=>{
        if(entity.ID!==1)throw new Error("Endpoint 1 only");
        const f=fields.find(f=>f.name===key);
        if(!f)throw new Error("Unknown configuration property");
        await entity.read(cluster,[f.id]);
    },
};
async function readAll(ep){
    await ep.read(cluster,[attribute]);
    for(let i=0;i<fields.length;i+=5)await ep.read(cluster,fields.slice(i,i+5).map(f=>f.id));
}
// Keep the full protocol and readback implementation; only simplify public UI.
const visible = new Set([
    "opening_time","closing_time","maximum_run_time","switch_reversal","motor_reversal",
    "apply_settings","reference_position","configuration_result","commissioned",
    "runtime_fault","settings_storage","settings_pending","output_fault",
]);
const descriptions = {
    opening_time:"Full opening travel time to the upper motor end position, in seconds. Staged until Apply settings.",
    closing_time:"Travel time from the upper reference to the desired closed position, in seconds. Staged until Apply settings.",
    maximum_run_time:"Maximum commanded output time in seconds. Software limit, staged until Apply settings.",
    switch_reversal:"Swap wall button directions only. Staged until Apply settings.",
    motor_reversal:"Swap logical output directions. Staged until Apply settings; invalidates position when changed.",
    apply_settings:"Apply and persist staged settings while stopped and buttons released.",
    reference_position:"Confirm an observed end position or mark position unknown. The next travel command references upward if needed. This setting itself does not move the output.",
    configuration_result:"Result of the last apply or reference request.",
    commissioned:"Whether a valid travel configuration is loaded.",
    runtime_fault:"Controller fault; movement blocked while latched.",
    settings_storage:"Persistent configuration storage status.",
    settings_pending:"Whether staged settings differ from applied settings.",
    output_fault:"Latched commanded-output fault; not contact feedback.",
};
const publicConfigFrom = {
    ...configFrom,
    convert:(...args)=>{
        const result=configFrom.convert(...args);
        return result && Object.fromEntries(Object.entries(result).filter(([k])=>visible.has(k)));
    },
};
const publicConfigTo = {...configTo,key:configTo.key.filter(k=>visible.has(k))};
export default {
    fingerprint:[
        {modelID:"HAVEN-B3Z-FULL-GPIO",manufacturerName:"aaifmpuq"},
        {modelID:"HAVEN-B3Z-COVER",manufacturerName:"aaifmpuq"},
    ],
    model:"HAVEN-B3Z-COVER",
    vendor:"HAVEN",
    description:"NOUS B3Z with HAVEN roller shutter firmware (time-based position)",
    ota:true,
    exposes:[e.cover_position(),e.binary("position_known",access.STATE,true,false)
        .withCategory("diagnostic").withDescription("Whether the time-based position estimate is known"),
        ...fields.filter(f=>visible.has(f.name)).map(f=>expose(f).withDescription(descriptions[f.name]))],
    fromZigbee:[coverFrom,publicConfigFrom],
    toZigbee:[coverTo,publicConfigTo],
    configure:async(device,coordinatorEndpoint)=>{
        const ep=device.getEndpoint(1);
        await ep.bind(cluster,coordinatorEndpoint);
        await ep.configureReporting(cluster,[{attribute,minimumReportInterval:1,maximumReportInterval:30,reportableChange:1}]);
        await readAll(ep);
    },
    onEvent:async(event)=>{
        if(event.type==="deviceAnnounce"||event.type==="start")await readAll(event.data.device.getEndpoint(1));
    },
};
