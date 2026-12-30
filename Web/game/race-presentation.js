import {clamp, ease, FINISH, exits} from './core.js';

export const sprintPower=leader=>ease((leader-FINISH+250)/230);
export const photoDuration=.7;

export function finalStretch(leader) {
  return ease((leader / FINISH - 2 / 3) * 3);
}

// Integrate a critically damped spring against the moving lead, separately
// from forward travel. A linear target between samples keeps the response
// consistent at 30, 60 and 120 Hz, including a change of leader mid-setback.
export class RaceCamera {
  reset(lead=0){
    this.target=this.offset=lead;
    this.velocity=0;
  }
  constructor(){this.reset()}
  update(lead,dt,room=Infinity){
    if(dt>0){
      const rate=9;
      const slope=(lead-this.target)/dt;
      const error=this.offset-this.target+2*slope/rate;
      const impulse=this.velocity-slope+rate*error;
      const decay=Math.exp(-rate*dt);
      this.offset=lead-2*slope/rate+(error+impulse*dt)*decay;
      this.velocity=slope+(impulse-rate*(error+impulse*dt))*decay;
      this.target=lead;
    }
    // Ease out any forward drift as a live runner nears the elimination plane.
    const drift=this.offset-lead;
    return drift>0 ? lead+Math.min(Math.max(0,room),drift*ease(room/2.5)) : this.offset;
  }
}

export function edgeRoom(game,leader){
  let room=Infinity;
  for(let i=0;i<game.runners.length;i++){
    const runner=game.runners[i];
    if(runner.alive)room=Math.min(room,exits[i]-(leader-game.position(runner)));
  }
  return room;
}

export function mobileResolutionScale(scale, meanFrameSeconds) {
  if (meanFrameSeconds > .021) return Math.max(.65, scale - .1);
  if (meanFrameSeconds < .0175) return Math.min(1, scale + .05);
  return scale;
}
