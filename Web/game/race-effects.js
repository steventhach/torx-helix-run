import * as T from 'three';
import {RADIUS,FINISH} from './core.js';

const cyan = new T.Color(0x62f5ff);
const amber = new T.Color(0xffa843);
const violet = new T.Color(0xb37cff);
const green = new T.Color(0x75ffd4);

// Single batch of tapered speed lines. The inner 70% of the screen stays
// clear. Each line moves from the track's vanishing point toward an edge.
function speedLines(scene,count){
  const positions=new T.BufferAttribute(new Float32Array(count*9),3).setUsage(T.DynamicDrawUsage);
  const rgb=new T.BufferAttribute(new Float32Array(count*9),3).setUsage(T.DynamicDrawUsage);
  const geometry=new T.BufferGeometry();
  geometry.setAttribute('position',positions);
  geometry.setAttribute('color',rgb);
  const mesh=new T.Mesh(geometry,new T.ShaderMaterial({
    transparent:true,depthTest:false,depthWrite:false,blending:T.AdditiveBlending,
    side:T.DoubleSide,forceSinglePass:true,vertexColors:true,
    vertexShader:`varying vec3 tint;
    void main(){tint=color;gl_Position=vec4(position,1.0);}`,
    fragmentShader:`varying vec3 tint;
    void main(){gl_FragColor=vec4(tint,1.0);}`
  }));
  mesh.frustumCulled=false;
  mesh.renderOrder=10;
  mesh.visible=false;
  scene.add(mesh);
  return (time,power)=>{
    mesh.visible=power>0;
    if(!mesh.visible)return;
    for(let i=0;i<count;i++){
      const phase=(time*(1.65+(i%5)*.24)+i*.38197)%1;
      const side=i%2?1:-1;
      const y=(i*.754877%1)*2-1;
      const x=side*(.71+.40*phase), end=x+side*(.06+.105*power);
      const tip=y*Math.abs(x), edge=y*Math.abs(end), width=.003+.0012*(i%4);
      const v=i*3;
      positions.setXYZ(v,x,tip,0);
      positions.setXYZ(v+1,end,edge-width,0);
      positions.setXYZ(v+2,end,edge+width,0);
      const color=i%3?cyan:amber, gain=power*Math.sin(Math.PI*phase)*.95;
      rgb.setXYZ(v,0,0,0);
      for(let j=1;j<=2;j++)rgb.setXYZ(v+j,color.r*gain,color.g*gain,color.b*gain);
    }
    positions.needsUpdate=rgb.needsUpdate=true;
  };
}

export function buildRaceEffects(scene, deckAt, mobile) {
  const lines=speedLines(scene,mobile?44:72);
  const count = mobile ? 64 : 112;
  const sparks = Array.from({length:count},()=>({end:-1}));
  const positions = new T.BufferAttribute(new Float32Array(count*6),3).setUsage(T.DynamicDrawUsage);
  const colors = new T.BufferAttribute(new Float32Array(count*6),3).setUsage(T.DynamicDrawUsage);
  const geometry = new T.BufferGeometry();
  geometry.setAttribute('position',positions);
  geometry.setAttribute('color',colors);
  const streaks = new T.LineSegments(geometry,new T.LineBasicMaterial({
    vertexColors:true, blending:T.AdditiveBlending, transparent:true, depthWrite:false, toneMapped:false
  }));
  streaks.frustumCulled=false;
  scene.add(streaks);
  const point = new T.Vector3(), tail = new T.Vector3();
  let cursor=0, nextAmbient=0;

  function burst(time, mark, lane, height, color, amount, forward, drop=0) {
    for(let i=0;i<amount;i++){
      const p=sparks[cursor++%count];
      p.start=time;
      p.end=time+(mark===FINISH ? .52 : .27)+Math.random()*.33;
      p.mark=mark;
      p.lane=lane;
      p.height=height;
      p.color=color;
      p.x=(Math.random()-.5)*(mark===FINISH ? 6 : 3.6);
      p.y=drop+Math.random()*2.7;
      p.z=forward+Math.random()*3;
    }
  }
  function event(type,time,mark,lane) {
    if(type==='boost')burst(time,mark,lane,.42,cyan,14,-7,-1.6);
    if(type==='fall')burst(time,mark,lane,.2,amber,16,1,-2.2);
    if(type==='respawn')burst(time,mark,lane,.18,green,13,0,1.1);
    if(type==='shock')burst(time,mark,lane,.92,violet,16,-1);
    if(type==='hit')burst(time,mark,lane,.65,amber,9,-2);
  }
  function celebrate(time){
    for(const side of [-1,1]){
      for(const color of [green,amber]){
        burst(time,FINISH,side*2.95,.12,color,count/8,-1,5.2);
        burst(time+.13,FINISH,side*2.95,.12,color,count/8,-2,4.4);
      }
    }
  }
  function draw(time,view,intensity,motion,sprint=0) {
    lines(time,motion?sprint:0);
    if(motion && intensity>.04 && time>=nextAmbient){
      nextAmbient=time+(mobile ? .16 : .11)/(1+intensity);
      const side=Math.random()<.5?-1:1;
      burst(time,view+9+Math.random()*17,side*3.08,.09,
        side>0?amber:cyan,2+Math.floor(3*intensity),-1);
    }
    let vertex=0;
    for(const p of sparks){
      if(time>=p.end || time<p.start)continue;
      const age=time-p.start;
      const height=p.height+p.y*age-4.8*age*age;
      const distance=p.mark-view+p.z*age;
      if(distance < -15 || distance > 46)continue;
      const lane=p.lane+p.x*age, angle=distance/RADIUS;
      const tailLength=p.mark===FINISH ? .092 : motion ? .04+.035*intensity : .036;
      deckAt(distance,lane,height,point);
      tail.copy(point);
      tail.x-=tailLength*(p.x*Math.cos(angle)-p.z*Math.sin(angle));
      tail.y-=tailLength*(p.y-9.6*age);
      tail.z+=tailLength*(p.x*Math.sin(angle)+p.z*Math.cos(angle));
      const fade=(p.end-time)/(p.end-p.start);
      positions.setXYZ(vertex,point.x,point.y,point.z);
      colors.setXYZ(vertex++,p.color.r*fade,p.color.g*fade,p.color.b*fade);
      positions.setXYZ(vertex,tail.x,tail.y,tail.z);
      colors.setXYZ(vertex++,0,0,0);
    }
    streaks.visible=vertex>0;
    geometry.setDrawRange(0,vertex);
    positions.needsUpdate=true;
    colors.needsUpdate=true;
  }
  function reset() {
    for(const p of sparks)p.end=-1;
    cursor=nextAmbient=0;
    lines(0,0);
    streaks.visible=false;
  }
  return {event,draw,reset,celebrate};
}
