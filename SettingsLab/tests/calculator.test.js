const assert=require('node:assert/strict');
const {DEFAULTS,calculate,valid}=require('../calculator');
const near=(actual,expected)=>assert.ok(Math.abs(actual-expected)<1e-8*Math.max(1,Math.abs(expected)));
const m=calculate(DEFAULTS);near(m.cm360,51.95454545454545);near(m.yawDegrees,.022);assert.equal(m.edpi,800);assert.equal(m.engineYaw,null);
let changed=calculate({...DEFAULTS,sensitivity:2,referenceDpi:400});near(changed.cm360,m.cm360);near(changed.yawDegrees,m.yawDegrees);
const factor=calculate({...DEFAULTS,calibrated:true,baseYaw:2.5,basePitch:1.25,invertY:true});near(factor.engineYaw,.022/2.5);near(factor.enginePitch,-.022/1.25);
assert.ok(!valid({...DEFAULTS,sensitivity:0}));assert.ok(!valid({...DEFAULTS,referenceDpi:NaN}));assert.ok(!valid({...DEFAULTS,calibrated:true,baseYaw:0}));assert.ok(!valid({...DEFAULTS,graphics:"Unknown"}));
for(let i=1;i<=1000;i++) {
 const p={...DEFAULTS,sensitivity:.05+i/100,referenceDpi:100+i*18,gameDpi:100+i*23};
 const v=calculate(p);near(v.cm360*p.gameDpi/2.54*v.yawDegrees,360);
}
console.log('PASS: settings calculator known values, invalid inputs, 1000 deterministic physical-turn checks');
