import * as T from 'three';

function surface(w,h,draw){
  const canvas=document.createElement('canvas');
  canvas.width=w;canvas.height=h;
  draw(canvas.getContext('2d'));
  const tex=new T.CanvasTexture(canvas);
  tex.colorSpace=T.SRGBColorSpace;
  return tex;
}

export function tube(){
  const map=surface(128,1024,c=>{
    const shine=c.createLinearGradient(0,0,128,0);
    for(const [at,color] of [[0,'#fffbeb'],[.08,'#ffffff'],[.24,'#b5b6bf'],[.43,'#787682'],[.72,'#a6b4c3'],[.92,'#fdf5ed'],[1,'#fffbeb']])shine.addColorStop(at,color);
    c.fillStyle=shine;c.fillRect(0,0,128,1024);
    for(let y=0;y<=1024;y+=256){
      c.fillStyle='#20232c';c.fillRect(0,y-14,128,28);
      c.fillStyle='#898f9a';c.fillRect(0,y-10,128,4);
      c.fillStyle='#ffffff';c.fillRect(0,y+7,128,2);
    }
  });
  return new T.MeshBasicMaterial({map,toneMapped:false});
}

export function chevrons(){
  const map=surface(1024,64,c=>{
    for(let x=128;x<1024;x+=256){
      c.fillStyle='#031222';c.fillRect(x-39,6,78,52);
      c.lineWidth=6;c.strokeStyle='#ecfdff';
      c.beginPath();c.moveTo(x-23,43);c.lineTo(x,21);c.lineTo(x+23,43);c.stroke();
    }
  });
  return new T.MeshBasicMaterial({map,alphaTest:.4,toneMapped:false,side:T.DoubleSide});
}

// Bake eight branching discharge patterns once. All charged gates advance
// together through one texture, without reallocating line geometry per frame.
export function lightning(){
  const frames=8;
  const map=surface(1024,128*frames,c=>{
    let seed=2347;
    const random=()=>((seed=Math.imul(seed,1664525)+1013904223>>>0)/4294967296);
    c.lineJoin='round';
    for(let f=0;f<frames;f++){
      c.save();c.translate(0,128*f);
      c.beginPath();c.rect(0,2,1024,124);c.clip();
      const wash=c.createLinearGradient(0,0,0,128);
      wash.addColorStop(0,'#005cff00');wash.addColorStop(.5,'#1584ffac');wash.addColorStop(1,'#005cff00');
      c.fillStyle=wash;c.fillRect(0,0,1024,128);
      for(const side of [-1,1]){
        const path=new Path2D();
        path.moveTo(8,64);
        for(let i=1;i<80;i++){
          const x=8+i*12.6;
          const y=64+side*(8+random()*20+Math.sin(i*.83)*6);
          path.lineTo(x,y);
          if(random()<.135){
            path.lineTo(x+11,y+side*13);
            path.lineTo(x+18,y+side*9);
            path.lineTo(x+26,y+side*(17+13*random()));
            path.moveTo(x,y);
          }
        }
        path.lineTo(1016,64);
        for(const [width,ink] of [[15,'#135af033'],[8,'#0e83ff77'],[4,'#58cbff'],[2.3,'#ffffff']]){
          c.lineWidth=width;c.strokeStyle=ink;c.stroke(path);
        }
      }
      for(const x of [12,256,512,768,1012]){
        const spot=c.createRadialGradient(x,64,0,x,64,44);
        spot.addColorStop(0,'#ffffff');spot.addColorStop(.29,'#6fecffc4');spot.addColorStop(1,'#237bff00');
        c.fillStyle=spot;c.fillRect(x-44,20,88,88);
      }
      c.restore();
    }
  });
  map.repeat.y=1/frames;
  map.generateMipmaps=false;map.minFilter=T.LinearFilter;
  const material=new T.MeshBasicMaterial({map,transparent:true,blending:T.AdditiveBlending,
    toneMapped:false,depthWrite:false,side:T.DoubleSide,forceSinglePass:true});
  function tick(time,motion,power){
    map.offset.y=motion?(Math.floor(Math.max(0,time)*15)%frames)/frames:0;
    material.opacity=motion?.92+.08*power:.63;
  }
  return {material,tick};
}
