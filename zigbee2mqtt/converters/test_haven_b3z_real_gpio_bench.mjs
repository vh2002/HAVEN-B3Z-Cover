import assert from "node:assert/strict";
import definition from "./haven_b3z_real_gpio_bench.mjs";
import sim from "./haven_b3z_real_sim.mjs";
assert.equal(definition.model,"HAVEN-B3Z-REAL-GPIO-TEST");
assert.equal(definition.ota,false);
assert.equal(sim.model,"HAVEN-B3Z-REAL-SET-SIM");
assert.ok(definition.exposes.some(e=>e.property==="commanded_output"));
assert.ok(!definition.exposes.some(e=>e.property==="simulated_output"));
const ep={ID:1,read:async(...a)=>calls.push(a),write:async(...a)=>calls.push(a)};
const calls=[];
assert.deepEqual(definition.fromZigbee[1].convert(null,{endpoint:ep,data:{[0xff28]:1}}),{commanded_output:"relay_1"});
await definition.toZigbee[1].convertGet(ep,"commanded_output");
assert.deepEqual(calls[0],["closuresWindowCovering",[0xff28]]);
await assert.rejects(definition.toZigbee[1].convertSet(ep,"commanded_output","relay_2"));
assert.deepEqual(sim.fromZigbee[1].convert(null,{endpoint:ep,data:{[0xff28]:1}}),{simulated_output:"relay_1"});

const exposed=definition.exposes.find(e=>e.property==="commanded_output");
assert.equal(typeof exposed.withDescription,"function");
assert.notEqual(exposed,sim.exposes.find(e=>e.property==="simulated_output"));
