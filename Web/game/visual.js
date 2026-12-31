import * as T from 'three';
import {clamp,ease} from './core.js';

// Filter the captured loop once, wrapping across its duplicate end key.
// Keep quaternion samples in the same hemisphere before averaging.
export function smoothStride(clip){
  for(const track of clip.tracks){
    const size=track.getValueSize(),n=track.times.length-1;
    if(n<5 || (size!==3 && size!==4))continue;
    const original=track.values.slice(),out=track.values;
    for(let i=0;i<n;i++){
      const index=i*size;
      out.fill(0,index,index+size);
      for(let k=-2;k<=2;k++){
        const sample=(i+n+k)%n*size;
        let weight=[6,4,1][Math.abs(k)]/16;
        if(size===4){
          let dot=0;
          for(let j=0;j<4;j++)dot+=original[index+j]*original[sample+j];
          if(dot<0)weight=-weight;
        }
        for(let j=0;j<size;j++)out[index+j]+=weight*original[sample+j];
      }
      if(size===4){
        const length=Math.hypot(out[index],out[index+1],out[index+2],out[index+3]);
        for(let j=0;j<4;j++)out[index+j]/=length;
      }
    }
    out.copyWithin(n*size,0,size);
  }
}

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
export const strideAt=(game,player,i)=>game.distance*.047+game.now*(1.26+.014*player.suit)+i*.217;
export function pose(actor,player,i,game,idleTime){
  const idle=game.phase==='hangar',t=idle?idleTime:game.now;
  const a=actor.actions,age=t-player.moved;
  const stride=idle?t*1.12:strideAt(game,player,i);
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
    if(actor.head)actor.head.quaternion.copy(actor.rawHead);
  }
  actor.mixer.update(0);
  (actor.rawHip ??= new T.Vector3()).copy(actor.hips.position);
  (actor.rawSpine ??= new T.Quaternion()).copy(actor.spine.quaternion);
  if(actor.head){
    (actor.rawHead ??= new T.Quaternion()).copy(actor.head.quaternion);
    if(idle){
      actor.head.rotateY(-.145+.025*Math.sin(t*1.9));
      actor.head.rotateX(.025+.014*Math.sin(t*2.4));
      const expression=actor.face.morphTargetInfluences;
      const blink=Math.exp(-Math.pow(((t%3.67)-2.27)/.058,2));
      expression[0]=expression[1]=blink;
      expression[2]=.055+.045*Math.sin(t*3.4);
      expression[3]=.13;expression[4]=.07;expression[5]=.06;
    }
  }
  // Preserve native timing: jump height, duck hip, landing compression and hit recoil.
  const impact=idle?0:ease((t-player.struck)/.105)*(1-ease((t-player.struck-.17)/.30));
  const landing=player.move==='jump'?.071*Math.exp(-Math.pow((boost?t-player.boostEnd-.034:age-.524)*23,2)):0;
  const hip=actor.hips;
  const swing=Math.sin(cycle*Math.PI*2)*run;
  hip.position.x+=.024*swing;
  actor.spine.rotateY(.067*swing);
  hip.position.y=T.MathUtils.lerp(hip.position.y,.418,fold)+.683*air-landing-.075*impact;
  hip.position.z+=.086*fold;
  if(fold>0)actor.spine.quaternion.slerp(actor.duckLean,.68*fold);
  actor.group.rotation.z=impact*.115;
  actor.group.rotation.x=impact*(player.charged?.11:-.18);
  actor.shadow.scale.set(.53-.1*air,.76-.12*air,1);
}
