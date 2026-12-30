import * as T from 'three';
import {clamp,ease} from './core.js';

export function contactShadow(){
  const c=document.createElement('canvas');c.width=c.height=64;
  const ctx=c.getContext('2d'),g=ctx.createRadialGradient(32,32,0,32,32,32);
  g.addColorStop(0,'#000000e0');g.addColorStop(.46,'#00000086');g.addColorStop(1,'#00000000');
  ctx.fillStyle=g;ctx.fillRect(0,0,64,64);
  return new T.MeshBasicMaterial({map:new T.CanvasTexture(c),transparent:true,depthWrite:false,opacity:.95});
}
export function poseWeights(runner,now) {
  const air = runner.air(now), jump = ease(air);
  const duck = runner.low(now)*(1-air);
  return {run:1-jump-duck,jump,duck};
}
export function pose(actor,player,i,game,idleTime){
  const idle=game.phase==='hangar',t=idle?idleTime:game.now;
  const a=actor.actions,age=t-player.moved;
  const stride=idle?t*.85:(game.distance*.093+t*(1.18+.019*player.suit)+i*.217);
  const cycle=stride-Math.floor(stride);
  const air=player.air(t), {run,jump:tuck,duck:fold}=poseWeights(player,t);
  const under=age<.115?.42*ease(age/.115):.42+.58*ease((age-.115)/.39);
  function sample(action,frac,weight){
    action.time=clamp(frac)*action.getClip().duration;
    action.setEffectiveWeight(weight);
  }
  const boost=player.boosted>=player.moved && player.move==='jump';
  const jumpPhase=boost ? .36+.64*(t-player.boosted)/(player.boostEnd-player.boosted) : age/.49;
  sample(a.run,cycle,run);sample(a.jump,jumpPhase,tuck);sample(a.duck,under,fold);
  // Restore the sampled pose before re-applying procedural offsets on a paused
  // or repeated frame. Three skips writing unchanged animation properties.
  if(actor.rawHip){
    actor.hips.position.copy(actor.rawHip);
    actor.spine.quaternion.copy(actor.rawSpine);
  }
  actor.mixer.update(0);
  (actor.rawHip ??= new T.Vector3()).copy(actor.hips.position);
  (actor.rawSpine ??= new T.Quaternion()).copy(actor.spine.quaternion);
  // Preserve native timing: jump height, duck hip, landing compression and hit recoil.
  const impact=idle?0:ease((t-player.struck)/.105)*(1-ease((t-player.struck-.17)/.30));
  const landing=player.move==='jump'?.071*Math.exp(-Math.pow((boost?t-player.boostEnd-.034:age-.524)*23,2)):0;
  const hip=actor.hips;
  hip.position.y=T.MathUtils.lerp(hip.position.y,.418,fold)+.683*air-landing-.075*impact;
  hip.position.z+=.086*fold;
  if(fold>0)actor.spine.quaternion.slerp(actor.duckLean,.68*fold);
  actor.group.rotation.z=impact*.115;
  actor.group.rotation.x=impact*(player.charged?.11:-.18);
  actor.shadow.scale.set(.53-.1*air,.76-.12*air,1);
}
