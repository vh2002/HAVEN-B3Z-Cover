import assert from "node:assert/strict";
import definition from "./haven_b3z_ui_bench.mjs";
assert.deepEqual(definition.fingerprint, [{modelID:"HAVEN-B3Z-UI-TEST",manufacturerName:"aaifmpuq"}]);
assert.equal(definition.exposes[0].type, "cover");
assert.deepEqual(definition.exposes[0].features.map(x=>x.name), ["state","position"]);
assert.equal(definition.extend.length,16);
const writable = new Set(["virtual_open_time_ms","virtual_close_time_ms","virtual_reference","switch_reversal","motor_reversal"]);
for (const ext of definition.extend) {
    const write = writable.has(ext.exposes[0].name);
    assert.equal(ext.exposes[0].access,write?7:5);
    assert.equal(typeof ext.toZigbee[0].convertSet,write?"function":"undefined");
}
const calls=[];
const ep={ID:1,command:async(...a)=>calls.push(["command",...a]),read:async(...a)=>calls.push(["read",...a]),bind:async(...a)=>calls.push(["bind",...a]),configureReporting:async(...a)=>calls.push(["report",...a])};
const device={getEndpoint:id=>{assert.equal(id,1);return ep;}};
const tz=definition.toZigbee[0],fz=definition.fromZigbee[0];
for(const p of [0,25,50,75,100]){
    assert.equal(await tz.convertSet(ep,"position",p),undefined);
    assert.deepEqual(calls.at(-1).slice(1,4),["closuresWindowCovering","goToLiftPercentage",{percentageliftvalue:100-p}]);
    assert.deepEqual(fz.convert(null,{endpoint:ep,data:{currentPositionLiftPercentage:100-p}}),
        {position:p,state:p===0?"CLOSE":"OPEN",position_known:true});
}
for(const [v,c] of [["OPEN","upOpen"],["CLOSE","downClose"],["STOP","stop"]]){
    assert.equal(await tz.convertSet(ep,"state",v),undefined);
    assert.equal(calls.at(-1)[2],c);
}
for(const p of [-1,101,255,1.5,"50",null,NaN])await assert.rejects(tz.convertSet(ep,"position",p));
await assert.rejects(tz.convertSet(ep,"state","TOGGLE"));
await assert.rejects(tz.convertSet({...ep,ID:2},"state","OPEN"));
for(const raw of [255,101,-1,null])assert.deepEqual(fz.convert(null,{endpoint:ep,data:{currentPositionLiftPercentage:raw}}),{position:null,state:null,position_known:false});
assert.equal(fz.convert(null,{endpoint:ep,data:{}}),undefined);
assert.equal(fz.convert(null,{endpoint:{ID:2},data:{currentPositionLiftPercentage:0}}),undefined);
await definition.configure(device,{ID:1});
assert.deepEqual(calls.slice(-3).map(x=>x[0]),["bind","report","read"]);
await definition.onEvent({type:"deviceAnnounce",data:{device}});
assert.equal(calls.at(-1)[0],"read");
await tz.convertGet(ep);
assert.equal(calls.at(-1)[0],"read");
