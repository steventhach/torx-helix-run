import * as T from 'three';
import {tube,chevrons,lightning} from './voltage.js';
import {ease,RADIUS,FINISH,clamp} from './core.js';

const amber=0xffb23c, rose=0xff5176;
const box=new T.BoxGeometry();
const plain=color=>new T.MeshBasicMaterial({color,toneMapped:false});
const steel=new T.MeshStandardMaterial({color:0x51697c,metalness:.58,roughness:.37});
function block(group,m,x,y,z,w,h,d) {
  const part=new T.Mesh(box,m);
  part.scale.set(w,h,d);
  part.position.set(x,y,z);
  group.add(part);
  return part;
}
function sign(label,ink) {
  const c=document.createElement('canvas');
  c.width=1024;c.height=128;
  const ctx=c.getContext('2d');
  ctx.fillStyle='#061221';ctx.fillRect(0,0,1024,128);
  ctx.fillStyle=ink;ctx.font='italic 900 90px system-ui';ctx.textAlign='center';
  ctx.fillText(label,512,96);
  for(let x of [0,832])for(let j=0;j<6;j++)for(let k=0;k<4;k++){
    if((j+k)%2===0)ctx.fillRect(x+j*32,k*32,32,32);
  }
  const tex=new T.CanvasTexture(c);tex.colorSpace=T.SRGBColorSpace;
  return new T.MeshBasicMaterial({map:tex,side:T.DoubleSide,toneMapped:false});
}
function summit(scene) {
  const root=new T.Group(), light=plain(0x70ffca);
  for(const x of [-3.11,3.11]){
    block(root,steel,x,1.74,0,.24,3.48,.26);
    block(root,light,x,1.74,.14,.09,3.48,.03);
  }
  // Two rows of checks lie on the incline, with luminous timing strips.
  const flag=document.createElement('canvas');
  flag.width=32;flag.height=2;
  const ctx=flag.getContext('2d');
  for(let x=0;x<32;x++)for(let y=0;y<2;y++){
    ctx.fillStyle=(x+y)%2?'#efffff':'#06192a';
    ctx.fillRect(x,y,1,1);
  }
  const map=new T.CanvasTexture(flag);
  map.colorSpace=T.SRGBColorSpace;
  map.magFilter=T.NearestFilter;
  const mat=new T.MeshBasicMaterial({map,toneMapped:false});
  const strip=new T.Mesh(new T.PlaneGeometry(6.2,.42),mat);
  strip.rotation.x=-Math.PI/2+Math.atan(.12);
  strip.position.y=.038;
  root.add(strip);
  for(const z of [-.25,.25])block(root,light,0,.038-.12*z,z,6.3,.014,.072);
  block(root,light,0,3.04,0,6.35,.054,.2);
  const panel=new T.Mesh(new T.PlaneGeometry(6.44,.805),sign('SUMMIT','#73ffcc'));
  panel.position.y=3.47;root.add(panel);
  scene.add(root);return root;
}

function rim(scene) {
  const root=new T.Group(), stripe=plain(0xffb03b);
  block(root,steel,0,-.17,0,6.42,.36,.18);
  block(root,stripe,0,.025,0,6.42,.044,.16);
  for(const x of [-3.09,3.09])block(root,stripe,x,-.38,0,.13,.79,.14);
  scene.add(root);
  return {root,stripe};
}
function arrows(double) {
  const c=document.createElement('canvas');c.width=1024;c.height=128;
  const ctx=c.getContext('2d');
  ctx.lineWidth=14;ctx.strokeStyle=double?'#6aecff':'#ffc24a';
  for(let x=128;x<1024;x+=256)for(const y of double?[15,68]:[40]){
    ctx.beginPath();ctx.moveTo(x-52,y+39);ctx.lineTo(x,y);ctx.lineTo(x+52,y+39);ctx.stroke();
  }
  const tex=new T.CanvasTexture(c);tex.colorSpace=T.SRGBColorSpace;
  return new T.MeshBasicMaterial({map:tex,toneMapped:false,transparent:true,depthWrite:false});
}
export function shifterHeight(rod,t) {
  const end=rod.needs==='jump'?.285:1.273;
  if(rod.kind!=='shifter'||t>=rod.lock)return end;
  const scan=.78+.49*Math.sin(t*12+rod.index);
  return T.MathUtils.lerp(scan,end,ease(1-(rod.lock-t)/.17));
}
export function buildGates(scene) {
  const cylinder=new T.CylinderGeometry(.076,.076,6.22,12);
  const pads=new T.PlaneGeometry(6.19,.54);
  const electric=lightning(), pipe=tube(), signsMaterial=chevrons();
  const boltPlane=new T.PlaneGeometry(6.29,.8);
  const arrowPlane=new T.PlaneGeometry(6.22,.39);
  const finish=summit(scene);
  const beaconMaterial=new T.MeshBasicMaterial({
    color:0x68ffca,transparent:true,opacity:0,depthWrite:false,blending:T.AdditiveBlending
  });
  const beacon=new T.Mesh(new T.CylinderGeometry(.29,1.35,16,18,1,true),beaconMaterial);
  scene.add(beacon);
  const riftGlow=new T.PlaneGeometry(5.9,.85);
  const signs=[arrows(false),arrows(true)];
  const breaks=Array.from({length:4},()=>{
    const a=rim(scene),b=rim(scene);
    const mark=new T.Mesh(new T.PlaneGeometry(5.75,.85),signs[0]);
    mark.rotation.x=-Math.PI/2+.12;
    mark.position.set(0,-.045,.57);
    a.root.add(mark);
    const glow=new T.Mesh(riftGlow,new T.MeshBasicMaterial({
      transparent:true,opacity:0,depthWrite:false,side:T.DoubleSide,blending:T.AdditiveBlending
    }));
    glow.position.set(0,-.48,-.11);
    a.root.add(glow);
    return {a,b,mark,glow};
  });
  const rods=Array.from({length:8},()=>{
    const rail=new T.Group(),root=new T.Group(),motor=new T.Group();
    const bar=new T.Mesh(cylinder,pipe.clone());
    bar.rotation.z=Math.PI/2;
    rail.add(bar);
    for(const x of [-3.08,3.08]){
      block(rail,steel,x,0,0,.25,.32,.38);
      block(motor,steel,x,.78,0,.12,1.56,.18);
      block(motor,bar.material,x,.78,.099,.04,1.45,.02);
      block(motor,bar.material,x,1.6,0,.21,.1,.22);
    }
    const glow=new T.Mesh(pads,new T.MeshBasicMaterial({
      transparent:true,opacity:.28,blending:T.AdditiveBlending,depthWrite:false
    }));
    glow.rotation.x=-Math.PI/2+.12;
    glow.position.y=.026;
    const arc=new T.Mesh(boltPlane,electric.material);
    arc.position.z=.088;
    const arrow=new T.Mesh(arrowPlane,signsMaterial);
    arrow.position.set(0,.085,.105);
    rail.add(arc,arrow);root.add(rail,glow,motor);scene.add(root);
    return {root,rail,glow,bar,arrow,arc,motor};
  });
  return function draw(game,view,deckAt,intensity,motion) {
    let ri=0,bi=0;
    electric.tick(game.now,motion,intensity);
    for(const {root} of rods)root.visible=false;
    for(const {a,b} of breaks)a.root.visible=b.root.visible=false;
    finish.visible=false;
    const summitDistance=FINISH-view;
    beacon.visible=game.race && game.phase!=='hangar' && summitDistance<57 && summitDistance>-3;
    if(beacon.visible){
      deckAt(summitDistance,0,11.6,beacon.position);
      beaconMaterial.opacity=clamp(1-summitDistance/57)*(.16+(motion ? .045*Math.sin(game.now*5) : 0));
    }
    function place(root,d){
      root.visible=true;
      deckAt(d,0,0,root.position);
      root.rotation.y=d/RADIUS;
    }
    for(const rod of game.gates) {
      const distance=rod.mark-view;
      if(distance+rod.width < -16||distance>42)continue;
      if(rod.kind==='finish'){place(finish,distance);continue}
      if(rod.width){
        if(bi>=breaks.length)continue;
        const {a,b,mark,glow}=breaks[bi++];
        const double=rod.kind==='double';
        place(a.root,distance);place(b.root,distance+rod.width);
        a.stripe.color.setHex(double?0x5cecff:amber);
        b.stripe.color.copy(a.stripe.color);
        mark.material=signs[Number(double)];
        glow.material.color.copy(a.stripe.color);
        const wave=motion ? .5+.5*Math.sin(game.now*5+rod.index) : .5;
        glow.material.opacity=.13+.07*wave+intensity*(.18+.06*wave);
        continue;
      }
      if(ri>=rods.length)continue;
      const {root,rail,glow,bar,arrow,arc,motor}=rods[ri++];
      place(root,distance);
      motor.visible=rod.kind==='shifter';
      const scan=motor.visible&&game.now<rod.lock;
      rail.position.y=shifterHeight(rod,game.now);
      bar.material.color.setHex(scan?0xbb86ff:rod.needs==='jump'?amber:rose);
      glow.material.color.copy(bar.material.color);
      const locked=motor.visible && !scan ? clamp(1-(game.now-rod.lock)/.34) : 0;
      glow.material.opacity=.24+.27*locked+.14*intensity;
      arc.visible=rod.charged||scan;
      arrow.visible=!scan;
      arrow.rotation.z=rod.needs==='jump'?0:Math.PI;
      if(rod.charged)glow.material.color.setHex(0x48caff);
    }
  };
}
