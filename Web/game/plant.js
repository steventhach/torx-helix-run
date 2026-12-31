import * as T from 'three';
import {RADIUS} from './core.js';

const tau=Math.PI*2;
function haloTexture(){
  const canvas=document.createElement('canvas');
  canvas.width=canvas.height=96;
  const ctx=canvas.getContext('2d'),gradient=ctx.createRadialGradient(48,48,0,48,48,48);
  for(const [at,alpha] of [[0,1],[.08,.82],[.24,.31],[.55,.072],[1,0]])
    gradient.addColorStop(at,'rgba(255,255,255,'+alpha+')');
  ctx.fillStyle=gradient;
  ctx.fillRect(0,0,96,96);
  return new T.CanvasTexture(canvas);
}

export function buildPlant(scene,racks,mobile){
  const frame=new T.Group();
  frame.position.x=-RADIUS;
  scene.add(frame);
  const pieces=[],lamps=[];
  const dummy=new T.Object3D();
  function part(group,a,r,y,w,h,d,color,lean=0){
    dummy.position.set(r*Math.cos(a),y,-r*Math.sin(a));
    dummy.rotation.set(lean,a,0,'YXZ');
    dummy.scale.set(w,h,d);
    dummy.updateMatrix();
    group.push([dummy.matrix.clone(),new T.Color(color)]);
  }
  for(let i=0;i<32;i++){
    const a=i*tau/32;
    part(pieces,a,25,0,.58,48,.44,0x374754);
    part(pieces,a,24.65,0,.19,48,.14,0x668494);
    for(const y of [-10,-2,6,14]){
      part(pieces,a+.098,25,y,.28,.26,4.96,0x526675);
      part(pieces,a+.098,25,y+4,.22,9.4,.17,0x263645,i%2?.55:-.55);
      part(pieces,a,24.48,y+.37,.52,.6,.83,0x151d29);
      part(lamps,a,24.16,y+.36,.14,.14,.64,i%3===0?0x73e6ff:0xffc278);
    }
  }
  function batch(parent,items,mat){
    const mesh=new T.InstancedMesh(new T.BoxGeometry(),mat,items.length);
    items.forEach(([matrix,color],i)=>{mesh.setMatrixAt(i,matrix);mesh.setColorAt(i,color)});
    parent.add(mesh);
  }
  batch(frame,pieces,new T.MeshStandardMaterial({roughness:.58,metalness:.35}));
  batch(frame,lamps,new T.MeshBasicMaterial({toneMapped:false,fog:false}));
  const banks=[];
  for(let i=0;i<36;i++){
    const a=i*tau/36;
    for(const y of [-6,-2,2,6]){
      part(banks,a,6.74,y,.19,.55,.23,0x243340);
      part(banks,a,6.86,y,.04,.34,.075,i%3?0xffb749:0x89eaff);
      part(banks,a+.087,6.66,y-.28,.08,.045,1.02,0x405361);
    }
  }
  const cabinet=new T.Group();
  racks.add(cabinet);
  batch(cabinet,banks,new T.MeshBasicMaterial({toneMapped:false}));
  const halo=haloTexture();
  const glows=new T.InstancedMesh(new T.PlaneGeometry(),new T.MeshBasicMaterial({
    map:halo,transparent:true,depthWrite:false,blending:T.AdditiveBlending,
    toneMapped:false,fog:false,opacity:.7
  }),lamps.length);
  lamps.forEach(([matrix,color],i)=>{
    const a=Math.floor(i/4)*tau/32;
    dummy.position.setFromMatrixPosition(matrix).addScaledVector(new T.Vector3(Math.cos(a),0,-Math.sin(a)),-.16);
    dummy.rotation.set(0,a-Math.PI/2,0);
    dummy.scale.set(4,3,1);
    dummy.updateMatrix();
    glows.setMatrixAt(i,dummy.matrix);
    glows.setColorAt(i,color);
  });
  frame.add(glows);
  // Steam rises in short, staggered columns inside the service gantry.
  // Billboard all twelve additive plumes in one draw. Their common texture
  // and blend mode let them share a single plane and a single clock.
  const haze=new T.MeshBasicMaterial({map:halo,color:0x8bd5f2,opacity:.2,transparent:true,
    blending:T.AdditiveBlending,depthWrite:false,fog:false});
  const drift=new T.Vector2();
  haze.onBeforeCompile=shader=>{
    shader.uniforms.drift={value:drift};
    shader.vertexShader='uniform vec2 drift;\n'+shader.vertexShader.replace('#include <project_vertex>',`
      vec4 center = instanceMatrix[3];
      center.y += drift.y * sin(drift.x + float(gl_InstanceID) * 13.);
      vec4 mvPosition = modelViewMatrix * center;
      mvPosition.xy += position.xy;
      gl_Position = projectionMatrix * mvPosition;
    `);
  };
  const mist=new T.InstancedMesh(new T.PlaneGeometry(4,16),haze,12);
  for(let i=0;i<mist.count;i++){
    const a=i*tau/mist.count;
    mist.setMatrixAt(i,new T.Matrix4().makeTranslation(18*Math.cos(a),0,-18*Math.sin(a)));
  }
  frame.add(mist);

  const count=mobile?38:70;
  const geo=new T.BufferGeometry();
  const vertices=new T.BufferAttribute(new Float32Array(count*6),3).setUsage(T.DynamicDrawUsage);
  const colors=new T.BufferAttribute(new Float32Array(count*6),3).setUsage(T.DynamicDrawUsage);
  geo.setAttribute('position',vertices);
  geo.setAttribute('color',colors);
  const sparks=new T.LineSegments(geo,new T.LineBasicMaterial({transparent:true,vertexColors:true,
    depthWrite:false,toneMapped:false,blending:T.AdditiveBlending}));
  sparks.frustumCulled=false;
  cabinet.add(sparks);
  const flare=new T.Sprite(new T.SpriteMaterial({map:halo,color:0xffad4a,depthWrite:false,
    toneMapped:false,blending:T.AdditiveBlending}));
  cabinet.add(flare);
  const particles=Array.from({length:count},(_,i)=>({
    delay:.27*Math.random(),vx:1.2+Math.random()*3.4,vy:Math.random()*3.6-1,
    vz:Math.random()*3.8-1.9,life:.32+Math.random()*.47,hot:i%4===0
  }));
  let next=0,born=-5,c=0,s=0,y=0,wasMenu=null;
  function update(time,distance,power,motion,menu){
    if(menu!==wasMenu){
      wasMenu=menu;
      born=-5;
      next=time+(menu?.3:3.42);
    }
    frame.rotation.y=-distance/RADIUS*.42;
    drift.set(time*.29,motion?4:0);
    const flash=time>=next && motion;
    if(flash){
      born=time;
      next=time+(1.1+Math.random()*.95)/(1+.55*power);
      // Select a real cabinet seam just ahead of the camera.
      const a=Math.round((distance+(menu?-5:3.5+Math.random()*3))/RADIUS*36/tau)*tau/36;
      c=Math.cos(a);s=Math.sin(a);y=menu?1.45:2;
      flare.position.set(c*6.94,y,-s*6.94);
    }
    const age=time-born;
    flare.visible=motion && age<.32;
    flare.scale.setScalar(1.55*Math.max(0,1-age/.32));
    sparks.visible=motion && age<1.1;
    if(!sparks.visible)return;
    let v=0;
    for(const p of particles){
      const t=age-p.delay;
      if(t<0||t>p.life)continue;
      const f=1-t/p.life;
      for(let j=0;j<2;j++){
        const u=Math.max(0,t-.052*j),r=6.97+p.vx*u,z=p.vz*u;
        vertices.setXYZ(v,r*c+z*s,y+p.vy*u-5.6*u*u,-r*s+z*c);
        const gain=j?.075:f;
        colors.setXYZ(v++,gain,gain*(p.hot?.91:.42),gain*(p.hot?.55:.035));
      }
    }
    geo.setDrawRange(0,v);
    vertices.needsUpdate=colors.needsUpdate=true;
    return flash;
  }
  return update;
}
