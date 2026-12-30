import * as T from 'three';
import {contactShadow,pose,smoothStride} from './visual.js';
import {ease} from './core.js';

export const colors = ['#ad86ff','#46a3ff','#35eed0','#ff4789','#ffbd44'];

// The optional mobile file holds one index buffer per GLB primitive.
// Reject stale or incomplete data as a unit and keep the original meshes.
export function mobileDetail(model,bytes){
  if(!bytes)return null;
  const parts=[];
  const data=new DataView(bytes);
  let cursor=0;
  model.traverse(child=>{
    if(!child.isSkinnedMesh)return;
    const geo=child.geometry;
    const full=geo.index;
    if(cursor+8>bytes.byteLength || data.getUint32(cursor,true)!==full.count)throw Error('Rig mismatch');
    const count=data.getUint32(cursor+4,true);
    cursor+=8;
    if(!count || count%3 || count>full.count)throw Error('Invalid mesh size');
    const indices=new Uint16Array(bytes,cursor,count);
    cursor+=count*2;
    if(indices.some(i=>i>=geo.attributes.position.count))throw Error('Invalid vertex');
    parts.push({geo,full,light:new T.BufferAttribute(indices,1)});
  });
  if(cursor!==bytes.byteLength)throw Error('Extra rig data');
  return menu=>{
    for(const {geo,full,light} of parts)geo.setIndex(menu?full:light);
  };
}

export function createActor(asset, suit, scene, lod) {
  const model = asset.scene, group = new T.Group();
  let detail, wasMenu;
  try { detail=mobileDetail(model,lod); } catch { /* Full rig is always playable. */ }
  group.add(model);
  scene.add(group);
  const mixer = new T.AnimationMixer(model);
  const clips = {};
  for (const clip of asset.animations) {
    const name = clip.name.toLowerCase();
    if(name==='run')smoothStride(clip);
    const action = mixer.clipAction(clip).play();
    action.setLoop(T.LoopOnce,1);
    action.clampWhenFinished=true;
    action.paused=true;
    clips[name] = action;
  }
  let face;
  model.traverse(child => {
    if (!child.isSkinnedMesh) return;
    child.frustumCulled = false;
    const m = child.material;
    if(child.morphTargetInfluences){
      face=child;
      m.roughness=.93;
      m.metalness=0;
      // Face sheets already contain soft portrait lighting. Keep detail
      // through the moving highlights on the forehead and cheekbones.
      m.color.setScalar(.48);
      m.emissiveMap=m.map;
      m.emissive.setScalar(.32);
    }
    if(!m.map){
      m.roughness=.72;
      m.metalness=.12;
      // Suppress the broad blue specular reflection on dark hair strands.
      m.onBeforeCompile=shader=>{
        shader.fragmentShader=shader.fragmentShader.replace('#include <opaque_fragment>',
          'outgoingLight *= mix(.23,1.,smoothstep(.025,.11,max(vColor.r,max(vColor.g,vColor.b))));\n#include <opaque_fragment>');
      };
    }
    if (m.map) {
      m.map.anisotropy = 2;
      m.metalness = Math.min(.16,m.metalness);
    }
  });
  const footprint = new T.Group();
  const shadow = new T.Mesh(new T.PlaneGeometry(2,2),contactShadow());
  const actor = {group,shadow,mixer,actions:clips,face,head:model.getObjectByName('Head'),
    hips:model.getObjectByName('Hips'),spine:model.getObjectByName('Spine'),
    duckLean:new T.Quaternion().setFromAxisAngle(new T.Vector3(1,0,0),-1.14)};
  const ring = new T.Mesh(new T.RingGeometry(.411,.435,48),
    new T.MeshBasicMaterial({color:colors[suit],side:T.DoubleSide,toneMapped:false}));
  ring.rotation.x = shadow.rotation.x = -Math.PI / 2;
  footprint.add(shadow,ring);
  scene.add(footprint);
  group.visible = footprint.visible = false;

  const flare = new T.Mesh(new T.RingGeometry(.24,.32,32),
    new T.MeshBasicMaterial({color:0x63eeff,transparent:true,side:T.DoubleSide,depthWrite:false,toneMapped:false}));
  flare.rotation.x=-Math.PI/2;
  group.add(flare);
  function update(p,game,clock,base,angle,index) {
    const now=game.now,menu=game.phase==='hangar',player=index===0;
    if(wasMenu!==menu){detail?.(menu);wasMenu=menu}
    const fade = p.alive ? 1 : 1 - ease((now-p.eliminated)/1.3);
    const fallAge=now-p.fall, returning=now-p.returnAt;
    const falling=returning<0;
    const flashing=returning>=0 && returning<.43;
    group.visible=fade>.02 && (!falling || fallAge<.48) &&
      (!flashing || Math.floor(returning*18)%2===0);
    const mark=game.position(p);
    const overGap=game.gates.some(r=>r.width && mark>=r.mark && mark<=r.mark+r.width);
    footprint.visible=p.alive && !falling && !overGap;
    if (!group.visible) return;
    group.position.copy(base);
    group.position.y -= 3*(1-fade);
    group.rotation.set(0,angle,0,'YXZ');
    pose(actor,p,index,game,clock);
    if(falling){
      group.position.y-=19*fallAge*fallAge;
      group.rotation.x-=1.3*fallAge;
      group.rotation.z+=1.9*fallAge;
    }
    const pulse=flashing?returning:now-p.boosted;
    flare.visible=!falling && pulse>=0 && pulse<.36;
    if(flare.visible){
      flare.scale.setScalar(.6+3.2*pulse);
      flare.position.y=flashing?pulse*4:.28-pulse;
      flare.material.opacity=1-pulse/.36;
    }
    footprint.position.copy(base);
    footprint.position.y+=.024;
    footprint.rotation.set(Math.atan(.12),angle,0,'YXZ');

    shadow.material.opacity = .95-.52*p.air(now);
    ring.scale.setScalar(player ? 1.12 : .86);
    ring.visible = !menu;
  }
  function hide() { group.visible = footprint.visible = false; }
  return {update,hide,portrait:face.material.map.image};
}
