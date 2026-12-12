// Explicitly separate capped GPIO bench from the symbolic profile.
// This definition is not an OTA release or a full-stroke actuator.
import simulation from "./haven_b3z_real_sim.mjs";

const rename = {simulated_output:"commanded_output"};
const physicalName = name => rename[name] ?? name;
const simulationName = name => Object.entries(rename).find(([,v])=>v===name)?.[0] ?? name;
const convertFrom = converter => ({
    ...converter,
    convert: (...args) => {
        const result = converter.convert(...args);
        return result && Object.fromEntries(Object.entries(result).map(([k,v])=>[physicalName(k),v]));
    },
});
const convertTo = converter => ({
    ...converter,
    key: converter.key.map(physicalName),
    convertSet: (entity,key,value,...args) => converter.convertSet(entity,simulationName(key),value,...args),
    convertGet: (entity,key,...args) => converter.convertGet(entity,simulationName(key),...args),
});
export default {
    ...simulation,
    fingerprint:[{modelID:"HAVEN-B3Z-REAL-GPIO-TEST",manufacturerName:"aaifmpuq"}],
    model:"HAVEN-B3Z-REAL-GPIO-TEST",
    description:"Compile-only capped GPIO bench, 2 s pulse ceiling; not for full-stroke use",
    ota:false,
    exposes:simulation.exposes.map(e=>{
        if(e.name==="position_known")return {...e,description:"Whether the time-based bench estimate is known"};
        if(e.name==="simulated_output")return {...e,name:"commanded_output",property:"commanded_output",description:"Commanded GPIO mask; not contact feedback"};
        if(e.name==="last_run_time")return {...e,description:"Last commanded GPIO-on time, not measured motor travel"};
        if(e.description?.includes("simulation")||e.description?.includes("Simulation"))
            return {...e,description:e.description.replaceAll("simulation","bench").replaceAll("Simulation","Bench")};
        return e;
    }),
    fromZigbee:simulation.fromZigbee.map(convertFrom),
    toZigbee:simulation.toZigbee.map(convertTo),
};
