import test from 'node:test';
import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import * as T from 'three';
import {GLTFLoader} from 'three/addons/loaders/GLTFLoader.js';
import {clone} from 'three/addons/utils/SkeletonUtils.js';
import {displayController} from './display.js';
import {mobileDetail} from './actors.js';
import {pose,smoothStride} from './visual.js';
import {Game,names} from './core.js';

test('fullscreen request is synchronous, respects denial and standalone mode',async()=>{
  let calls=0;
  const win={navigator:{standalone:false},matchMedia:()=>({matches:false})};
  const root={requestFullscreen(o){calls++;assert.equal(o.navigationUI,'hide');return Promise.reject(new Error('blocked'))}};
  const doc={documentElement:root};const ui=displayController(doc,win);
  const r=ui.enter();assert.equal(calls,1);assert.equal(await r,false);
  doc.fullscreenEnabled=false;assert.equal(await ui.enter(),false);assert.equal(calls,1);
  root.webkitRequestFullscreen=()=>{calls++;doc.webkitFullscreenElement=root};
  assert.equal(await ui.enter(),true);assert.equal(calls,2);assert.equal(ui.active(),true);
  doc.webkitExitFullscreen=()=>{doc.webkitFullscreenElement=null};await ui.exit();
  win.navigator.standalone=true;assert.equal(await ui.enter(),true);assert.equal(calls,2);
});
test('manifest icons, start path and touch icon are present',async()=>{
  const m=JSON.parse(await readFile('public/manifest.webmanifest','utf8'));
  assert.equal(m.start_url,'/');assert.equal(m.display,'standalone');assert.equal(m.orientation,'landscape');
  for(const icon of [...m.icons,{src:'/torx-180.png',sizes:'180x180'}]){
    const f=await readFile('public'+icon.src);
    assert.equal(f.readUInt32BE(16)+'x'+f.readUInt32BE(20),icon.sizes);
  }
});
test('all original rigs import, clone and animate on the web gameplay clock',async()=>{
  // Node has no bitmap decoder. Check the embedded JPEG streams here and decode separately with Pillow.
  globalThis.self=globalThis;
  globalThis.createImageBitmap=async blob=>{
    const bytes=Buffer.from(await blob.arrayBuffer());
    assert.equal(bytes.readUInt16BE(0),0xffd8);assert.equal(bytes.readUInt16BE(bytes.length-2),0xffd9);
    return {width:1,height:1,close(){}};
  };
  const loader=new GLTFLoader();
  for (const [id,name] of names.entries()){
    const bytes=await readFile('public/rigs/'+name+'.glb');
    const gltf=await loader.parseAsync(bytes.buffer.slice(bytes.byteOffset,bytes.byteOffset+bytes.length),'');
    const body=clone(gltf.scene);
    let textured=0,morphs=0,parts=0;
    body.traverse(o=>{if(o.isSkinnedMesh){
      parts++;if(o.material.map?.image)textured++;if(o.morphTargetInfluences?.length===6)morphs++;
      assert(o.skeleton.bones.length>=15);
      assert(o.geometry.index.array instanceof Uint16Array);
      assert(o.geometry.index.array.every(index=>index<o.geometry.attributes.position.count));
    }});
    assert.deepEqual([parts,textured,morphs],[3,2,1],name);
    const lod=await readFile('public/rigs/'+name+'.lod');
    const lodBytes=lod.buffer.slice(lod.byteOffset,lod.byteOffset+lod.length);
    const indices=[];
    body.traverse(o=>{if(o.isSkinnedMesh)indices.push(o.geometry)});
    const full=indices.map(geo=>geo.index);
    const detail=mobileDetail(body,lodBytes);
    detail(false);
    indices.forEach((geo,i)=>assert.ok(geo.index.count>0 && geo.index.count<=full[i].count*.25));
    detail(true);
    indices.forEach((geo,i)=>assert.equal(geo.index,full[i]));
    assert.throws(()=>mobileDetail(body,lodBytes.slice(0,-2)));
    const mixer=new T.AnimationMixer(body),actions={};
    const run=gltf.animations.find(clip=>clip.name==='Run');
    smoothStride(run);
    for(const track of run.tracks){
      const size=track.getValueSize(),v=track.values;
      assert.ok(v.every(Number.isFinite));
      for(let j=0;j<size;j++)assert.ok(Math.abs(v[j]-v[v.length-size+j])<1e-6);
      if(size===4)for(let j=0;j<v.length;j+=4)
        assert.ok(Math.abs(Math.hypot(...v.subarray(j,j+4))-1)<1e-5);
    }
    for(const clip of gltf.animations){
      const a=mixer.clipAction(clip);a.setLoop(T.LoopOnce,1);a.clampWhenFinished=true;a.play();a.paused=true;actions[clip.name.toLowerCase()]=a;
    }
    const a={mixer,actions,group:new T.Group(),shadow:new T.Group(),hips:body.getObjectByName('Hips'),spine:body.getObjectByName('Spine'),duckLean:new T.Quaternion().setFromAxisAngle(new T.Vector3(1,0,0),-1.14)};
    a.head=body.getObjectByName('Head');
    a.face=body.getObjectByName(name+'Face');
    const g=new Game();g.chosen=id;g.mode='solo';g.begin(21);g.step(3);const p=g.runners[0];
    g.phase='hangar';
    pose(a,p,0,g,.17);
    const head=a.head.quaternion.clone();
    pose(a,p,0,g,.17);
    assert.ok(head.angleTo(a.head.quaternion)<.001);
    g.phase='race';
    for(const [move,t,lo,hi] of [['run',0,.60,1.08],['jump',.245,1.5,1.7],['duck',.25,.4,.45],['run',.54,.6,1.08]]){
      if(move!=='run')g.action(move);g.step(t);pose(a,p,0,g,0);
      body.updateMatrixWorld(true);
      assert(a.hips.position.y>lo&&a.hips.position.y<hi,name+' '+move+' '+a.hips.position.y);
      assert(body.getObjectByName('LeftLeg').matrixWorld.elements.every(Number.isFinite));
      g.step(.52);
    }
  }
});
import {bindSwipes} from './swipes.js';
test('one action per swipe, including fast release, cancellation and no held duck',()=>{
  const canvas=new EventTarget(),g=new Game(),actions=[];
  g.mode='solo';g.begin(11);g.step(3);
  bindSwipes(canvas,()=>g.phase==='race',m=>{actions.push(m);g.action(m)},()=>390);
  const send=(type,y,x=20)=>canvas.dispatchEvent(Object.assign(new Event('pointer'+type),{clientY:y,clientX:x,pointerId:1}));
  send('down',50);send('move',91);send('move',140);g.step(.56);
  assert.equal(g.runners[0].low(g.now),0);send('up',140);
  send('down',70);send('up',22);send('down',100);send('cancel',100);send('up',140);
  send('down',80);send('up',110,200);
  assert.deepEqual(actions,['duck','jump']);
});
