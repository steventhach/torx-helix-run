import {test} from 'node:test';
import assert from 'node:assert/strict';
import * as T from 'three';
import {Game,FINISH,SPACE,GAIN,exits,lanes,RADIUS,raceLens} from './core.js';
import {shifterHeight} from './gates.js';
import {wetDeck} from './deck.js';
import {bindSwipes} from './swipes.js';
import {finalStretch,RaceCamera,edgeRoom,sprintPower,mobileResolutionScale} from './race-presentation.js';

test('wet deck follows the Shifter lock on race time, ignores gaps and resets after a run',()=>{
  const holes=Array.from({length:4},()=>new T.Vector2(1000,1000));
  const floor=wetDeck(null,null,holes);
  const bars=floor.material.uniforms.bars.value;
  const gates=[{mark:42,width:4},{mark:51,kind:'shifter',needs:'duck',lock:8},
    {mark:64,charged:true}];
  floor.update(103,40,gates,0,true,7.99);
  assert.equal(bars[0].x,11);
  assert.ok(bars[0].w>bars[0].y);
  assert.equal(bars[1].x,24);
  assert.ok(bars[1].w>bars[1].z);
  floor.update(104,41,gates,0,true,8);
  assert.ok(bars[0].y>bars[0].w);
  floor.update(105,0,[],0,false,0);
  assert.ok(bars.every(v=>v.x===1000));
  assert.equal(floor.material.uniforms.phase.value,0);
});

test('Race camera damps gains and setbacks without a snap or frame-rate bias',()=>{
  const trace=hz=>{
    const cam=new RaceCamera(), samples=[];
    for(let i=1;i<=hz*2;i++){
      const t=i/hz;
      const lead=t<=.5 ? t : .5-Math.min(1,(t-.5)*2)*3.72;
      const view=cam.update(lead,1/hz);
      if(i%(hz/6)===0)samples.push(view);
      assert.equal(cam.update(lead,0),view);
    }
    assert.ok(samples[2]>0 && samples[2]<.5);
    assert.ok(samples[5]>-3.22 && samples[5]<0);
    assert.ok(Math.abs(samples.at(-1)+3.22)<.002);
    cam.reset();
    assert.equal(cam.update(0,1/hz),0);
    return samples;
  };
  const reference=trace(144);
  for(const hz of [24,30,60,120]){
    trace(hz).forEach((v,i)=>assert.ok(Math.abs(v-reference[i])<1e-9));
  }
});
test('camera protects the trailing plane and sprint cues only start in the last 250 m',()=>{
  const g=start(), cam=new RaceCamera();
  g.runners[0].offset=-exits[0]+.1;
  const room=edgeRoom(g,g.leader);
  assert.ok(Math.abs(room-.1)<1e-6);
  cam.reset(2);
  assert.ok(cam.update(0,1/60,room)<=room);
  assert.equal(sprintPower(FINISH-250),0);
  assert.ok(sprintPower(FINISH-100)>.5);
  assert.equal(sprintPower(FINISH),1);
});

test('summit effects ramp in the final third and mobile resolution stays bounded',()=>{
  assert.equal(finalStretch(FINISH*2/3),0);
  assert.ok(Math.abs(finalStretch(FINISH*5/6)-.5)<1e-8);
  assert.equal(finalStretch(FINISH),1);
  assert.equal(mobileResolutionScale(1,.016),1);
  assert.equal(mobileResolutionScale(1,.026),.9);
  assert.equal(mobileResolutionScale(.65,.026),.65);
  assert.equal(mobileResolutionScale(.8,.019),.8);
  assert.ok(mobileResolutionScale(.8,.016)>.8);
});

function start(mode='race',seed=123){
  const g=new Game();g.mode=mode;g.begin(seed);g.step(3);
  return g;
}
function approach(g,seconds=.21){
  const wait=g.runners[0].nextTime-g.now-seconds;
  assert.ok(wait>=0);
  g.step(wait);
}
function clear(g){
  const p=g.runners[0],before=p.points;
  approach(g);g.action(g.target.needs);g.step(.22);
  if(p.inGap){g.action('jump');g.step(.18)}
  assert.equal(p.points,before+1);
}
function findGate(g,kind){
  for(let i=0;i<15&&g.target.kind!==kind;i++)clear(g);
  assert.equal(g.target.kind,kind);
}
function perfect(seed,hz) {
  const g=start('race',seed),p=g.runners[0];
  for(let i=0;i<120*hz&&g.phase==='race';i++){
    if(p.inGap && p.boosted<p.moved)g.action('jump');
    else if(p.nextTime-g.now<=.21 && g.now-p.moved>.4 && g.target.needs)g.action(g.target.needs);
    g.step(1/hz);
    assert.ok(g.gates.length<=12);
    assert.ok(g.gates.filter(r=>r.width&&r.mark-g.view<=42&&r.mark+r.width-g.view>=-16).length<=4);
  }
  assert.equal(p.hits,0);
  assert.ok(g.winners.includes(0));
  assert.equal(g.reason,'summit');
  assert.ok(Math.abs(g.position(p)-FINISH)<1e-5);
  return g.runners.map(r=>[r.hits,r.points,r.alive]);
}

test('clears advance the runner and misses move the next crossing back',()=>{
  const g=start(),p=g.runners[0];
  clear(g);assert.equal(p.offset,GAIN);
  assert.ok(p.nextTime<g.target.at);
  approach(g,0);g.step(.3);
  assert.equal(p.offset,GAIN-SPACE);
  assert.ok(p.nextTime>g.target.at);
  assert.equal(g.view,g.leader);
});
test('Race requires reaching the summit even alone and after seven hits',()=>{
  const g=start(),p=g.runners[0];
  for(let i=1;i<4;i++)g.eliminate(i);
  g.step(18);
  assert.ok(p.hits>=7 && p.alive);
  assert.equal(g.phase,'race');
  g.step(100);
  assert.equal(g.reason,'summit');
  assert.deepEqual(g.winners,[0]);
  assert.ok(Math.abs(g.position(p)-FINISH)<1e-6);
});
test('Race ends at the trailing camera edge with no false winner',()=>{
  const g=start();g.step(40);
  assert.equal(g.reason,'trailing');assert.deepEqual(g.winners,[]);
  assert.ok(g.runners[0].hits<7);
  assert.ok(g.leader-g.position(g.runners[0])>=exits[0]);
  g.begin(123);
  assert.equal(g.active,4);assert.equal(g.runners[0].hits,0);
  assert.equal(g.runners[0].offset,0);assert.equal(g.reason,'');
});
test('camera cutoffs project beyond the screen at phone and desktop aspects',()=>{
  for(const aspect of [390/844,844/390,16/9]){
    const c=new T.PerspectiveCamera(2*Math.atan(raceLens.halfWidth/aspect)*180/Math.PI,aspect,.08,115);
    c.position.set(...raceLens.eye);c.lookAt(...raceLens.aim);c.updateMatrixWorld();
    lanes.forEach((x,i)=>{
      const d=exits[i],r=RADIUS+x;
      const screen=new T.Vector3(r*Math.cos(d/RADIUS)-RADIUS,.9-.12*d,r*Math.sin(d/RADIUS)).project(c);
      assert.ok(screen.x < -1 && screen.x > -1.17);
    });
  }
});
test('first Shifter moves and locks to a common height before the first crossing',()=>{
  const g=start();findGate(g,'shifter');
  const r=g.target,lock=r.lock;
  assert.ok(lock<=g.runners[0].nextTime-.48+1e-6);
  assert.notEqual(shifterHeight(r,lock-.5),shifterHeight(r,lock-.3));
  const height=r.needs==='jump'?.285:1.273;
  assert.equal(shifterHeight(r,lock),height);
  assert.equal(shifterHeight(r,lock+2),height);
  clear(g);assert.equal(r.lock,lock);
});
test('one jump clears a single Rift, a double needs a distinct airborne boost',()=>{
  const g=start('solo');findGate(g,'rift');clear(g);findGate(g,'double');
  const p=g.runners[0];approach(g);g.action('jump');g.step(.22);
  assert.equal(p.inGap,true);g.step(.2);
  assert.equal(p.hits,1);assert.ok(p.returning);
  assert.equal(p.offset,-3*SPACE);
});
test('fast and late double swipes each give one boost and a safe landing',()=>{
  for(const delay of [.09,.21,.36]){
    const g=start('solo'),p=g.runners[0],canvas=new EventTarget();
    findGate(g,'double');approach(g);
    const before=p.points;
    bindSwipes(canvas,()=>true,m=>g.action(m),()=>390);
    function flick(){
      for(const [type,y] of [['down',150],['move',80],['up',40]])
        canvas.dispatchEvent(Object.assign(new Event('pointer'+type),{clientY:y,clientX:5,pointerId:1}));
    }
    flick();g.step(delay);flick();g.step(.45);
    assert.equal(p.points,before+1);assert.equal(p.hits,0);
    assert.equal(g.events.filter(e=>e.type==='boost').length,1);
  }
});
test('failed Rift delays return, ignores inputs, and costs three spaces while rivals run',()=>{
  const g=start('practice');findGate(g,'rift');
  const r=g.target,p=g.runners[0];
  approach(g,0);g.step(.015);
  const mark=g.position(g.runners[1]);
  assert.equal(p.hits,1);assert.equal(p.offset,-3*SPACE);
  assert.ok(p.returnAt-p.fall>=.58-1e-6);
  g.action('jump');assert.equal(p.move,'run');
  g.step(p.returnAt-g.now+.001);
  assert.ok(g.position(g.runners[1])>mark);
  assert.ok(g.position(p)>r.mark+r.width);
  assert.ok(g.events.some(e=>e.type==='respawn'&&e.i===0));
  clear(g);
});
test('simulation pauses during a gap and the second swipe still works on resume',()=>{
  const g=start('race');findGate(g,'double');approach(g);
  g.action('jump');g.step(.22);const t=g.now;g.phase='paused';g.step(9);
  assert.equal(g.now,t);g.phase='race';g.action('jump');g.step(.2);
  assert.equal(g.runners[0].hits,0);
});
test('summit, obstacle results and AI agree across frame rates',()=>{
  for(const seed of [23,123,567,987])assert.deepEqual(perfect(seed,24),perfect(seed,144));
});
