import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {names, Runner} from './core.js';
import {poseWeights} from './visual.js';
import {drawingScale, immersive, fitScreen} from './display.js';

for (const name of names) test(name+' has two embedded texture maps and three motion clips',()=>{
  const b=readFileSync('public/rigs/'+name+'.glb');
  assert.equal(b.readUInt32LE(8),b.length);
  const end=20+b.readUInt32LE(12);
  const doc=JSON.parse(b.subarray(20,end));
  assert.deepEqual(doc.animations.map(a=>a.name),['Run','Jump','Duck']);
  const maps=doc.materials.flatMap(m=>m.pbrMetallicRoughness.baseColorTexture?.index??[]);
  assert.equal(new Set(maps).size,2);
  for (const texture of maps) {
    const image=doc.images[doc.textures[texture].source];
    assert.equal(image.mimeType,'image/jpeg');
    const view=doc.bufferViews[image.bufferView];
    const start=end+8+(view.byteOffset||0);
    assert.equal(b.readUInt16BE(start),0xffd8);
    assert.equal(b.readUInt16BE(start+view.byteLength-2),0xffd9);
  }
});

test('jump and duck blends track game time and recover a full stride',()=>{
  for(const move of ['jump','duck']) {
    const r=new Runner(0);
    r.act(move,0);
    assert.equal(poseWeights(r,0).run,1);
    assert.equal(poseWeights(r,.245)[move],1);
    assert.equal(poseWeights(r,.5).run,1);
    for(let i=0;i<=100;i++) {
      const {jump,duck,run}=poseWeights(r,i/180);
      assert.equal(jump+duck+run,1);
      assert.ok(Math.min(jump,duck,run)>=0);
    }
  }
});
test('phone render cost stays bounded across orientation changes',()=>{
  for(const [w,h] of [[844,390],[390,844],[2560,1440]]) {
    const scale=drawingScale(w,h,3,true);
    assert.ok(w*h*scale**2<=1350001);
    assert.equal(scale,drawingScale(h,w,3,true));
  }
});
test('orientation lock only follows successful entry',async()=>{
  const win={navigator:{},matchMedia:()=>({matches:false})};
  const calls=[];
  const orientation={lock:async value=>calls.push(value)};
  const doc={documentElement:{requestFullscreen:async()=>calls.push('enter')}};
  const entry=immersive(doc,orientation,win);
  assert.deepEqual(calls,['enter']);
  await entry;
  assert.deepEqual(calls,['enter','landscape']);
  await immersive({documentElement:{}},orientation,win);
  assert.equal(calls.length,2);
});

test('drawing buffer resizes once before paint and ignores duplicate viewport signals',t=>{
  const events=new EventTarget(), area={clientWidth:844,clientHeight:390};
  for(const [key,value] of Object.entries({
    window:events,document:Object.assign(events,{getElementById:()=>area}),
    screen:{},devicePixelRatio:2,ResizeObserver:class{observe(){}}
  })){
    const old=Object.getOwnPropertyDescriptor(globalThis,key);
    Object.defineProperty(globalThis,key,{value,configurable:true});
    t.after(()=>old?Object.defineProperty(globalThis,key,old):delete globalThis[key]);
  }
  let calls=0;
  const camera={updateProjectionMatrix(){}};
  const sync=fitScreen({setDrawingBufferSize(){calls++}},camera,true);
  assert.equal(sync(1),true);
  events.dispatchEvent(new Event('resize'));
  assert.equal(sync(1),false);
  assert.equal(sync(.9),true);
  area.clientWidth=390;area.clientHeight=844;
  events.dispatchEvent(new Event('orientationchange'));
  assert.equal(calls,2);
  assert.equal(sync(.9),true);
  assert.equal(camera.aspect,390/844);
  assert.equal(calls,3);
});
