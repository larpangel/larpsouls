'use strict';
(function(root) {
 const DEFAULTS=Object.freeze({sensitivity:1,referenceDpi:800,gameDpi:800,yaw:.022,pitch:.022,invertY:false,fov:90,graphics:'Laptop',baseYaw:1,basePitch:1,calibrated:false});
 const inRange=(v,lo,hi)=>Number.isFinite(v)&&v>=lo&&v<=hi;
 function calculate(p) {
  if(!inRange(p.sensitivity,.01,25)||!inRange(p.referenceDpi,100,32000)||!inRange(p.gameDpi,100,32000)||
     !inRange(p.yaw,.001,.1)||!inRange(p.pitch,.001,.1))return null;
  const ratio=p.referenceDpi/p.gameDpi;
  const yawDegrees=p.sensitivity*p.yaw*ratio,pitchDegrees=p.sensitivity*p.pitch*ratio;
  const edpi=p.sensitivity*p.referenceDpi;
  const cm360=360*2.54/(p.sensitivity*p.yaw*p.referenceDpi);
  const calibrated=p.calibrated===true&&inRange(p.baseYaw,.00001,100)&&inRange(p.basePitch,.00001,100);
  return {edpi,cm360,yawDegrees,pitchDegrees,calibrated,engineYaw:calibrated?yawDegrees/p.baseYaw:null,enginePitch:calibrated?pitchDegrees/p.basePitch*(p.invertY?-1:1):null};
 }
 function valid(p){return calculate(p)!==null&&inRange(p.fov,60,120)&&(p.graphics==='Laptop'||p.graphics==='Cinematic')&&typeof p.invertY==='boolean'&&(!p.calibrated||(inRange(p.baseYaw,.00001,100)&&inRange(p.basePitch,.00001,100)))}
 const api={DEFAULTS,calculate,valid};
 if(typeof module!=='undefined'&&module.exports)module.exports=api;else root.LarpsoulsMouseCalculator=api;
})(typeof globalThis!=='undefined'?globalThis:this);
