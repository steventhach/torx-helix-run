import * as T from 'three';
import {RADIUS} from './core.js';

// Shade the curved surface in lane coordinates. Reflections stay on the
// moving panels and are clipped together with the LEDs at each Rift.
export function wetDeck(steel,vault,holes){
  const bars=Array.from({length:4},()=>new T.Vector4());
  const uniforms={
    steel:{value:steel},vault:{value:vault},holes:{value:holes},bars:{value:bars},
    travel:{value:0},phase:{value:0},power:{value:0},rotationAngle:{value:0}
  };
  const material=new T.ShaderMaterial({
    uniforms,side:T.DoubleSide,
    vertexShader:`
      varying vec2 deck;
      varying vec3 world;
      void main(){
        deck=vec2(uv.x*2.-3.15,uv.y/.31);
        world=position;
        gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);
      }`,
    fragmentShader:`
      varying vec2 deck;
      varying vec3 world;
      uniform sampler2D steel,vault;
      uniform vec2 holes[4];
      uniform vec4 bars[4];
      uniform float travel,phase,power,rotationAngle;
      void main(){
        float s=deck.y, x=deck.x, edge=3.15-abs(x);
        for(int i=0;i<4;i++)if(s>holes[i].x && s<holes[i].y) discard;
        float along=s+travel;
        float band=.5+.5*cos(along*.7854-phase);
        vec3 cold=vec3(.025,.69,1.),gold=vec3(1.,.354,.034);
        vec3 led=mix(cold,gold,smoothstep(.52,.82,band+power*.27));
        float depth=1.-.93*smoothstep(12.,105.,abs(s));
        if(x>4.){
          float line=abs(x-5.05);
          float block=1.-smoothstep(.42,.45,abs(fract(along*1.25)-.5));
          vec3 trim=vec3(.014,.024,.038)+led*block*(.72*exp(-24.*line)+.06);
          gl_FragColor=vec4(trim*depth,1.);
          #include <colorspace_fragment>
          return;
        }
        vec2 tile=vec2((x+2.84)/2.84,along*.3125);
        float grain=texture2D(steel,tile).r;
        float streak=texture2D(steel,tile*vec2(.42,1.83)).r;
        vec3 eye=normalize(world-cameraPosition);
        vec3 normal=normalize(vec3(.12*sin(s/10.25),1.,.12*cos(s/10.25)));
        vec3 bounce=reflect(eye,normal);
        vec2 wall=vec2(atan(bounce.x,bounce.z)*.63662+rotationAngle,bounce.y*1.65);
        vec3 sheen=texture2D(vault,wall+vec2(grain-.055,streak-.055)*.55).rgb;
        float wet=clamp(1.-abs(dot(eye,normal)),0.,1.);
        float seam=abs(fract(tile.y+.5)-.5)*3.2;
        vec3 col=vec3(.43,.58,.71)*grain*(.58+.46*wet)+sheen*(.31+1.18*wet);
        col*=.49+.51*smoothstep(.006,.029,seam);
        col+=vec3(.025,.05,.065)*pow(max(0.,cos(along*1.963495)),10.)*wet;
        float ledAt=abs(edge-.12);
        float cell=abs(fract(along*2.5)-.5);
        float blocks=1.-smoothstep(.385,.46,cell);
        float lip=1.-smoothstep(.04,.061,ledAt);
        float paint=step(.55,fract(along*4.+edge*2.5))*step(.45,fract(along*.3125));
        col=mix(col,vec3(.34,.075,.012),paint*step(.21,edge)*step(edge,.36)*.87);
        col+=led*(.28+.72*blocks)*(lip*(1.15+power)+.49*exp(-13.*ledAt));
        col+=led*exp(-4.*edge)*grain*1.35;
        for(int i=0;i<4;i++){
          vec4 bar=bars[i];
          float d=s-bar.x;
          float dist=abs(d+(grain-.055)*1.35);
          col+=bar.yzw*(.13*exp(-2.4*dist)+grain*.93*exp(-8.*dist));
        }
        col*=depth;
        if(!gl_FrontFacing)col*=.09;
        gl_FragColor=vec4(col,1.);
        #include <colorspace_fragment>
      }`
  });
  function update(time,distance,gates,power,motion,raceTime){
    uniforms.travel.value=distance%320;
    uniforms.rotationAngle.value=-distance/RADIUS*2/Math.PI;
    uniforms.phase.value=motion?time*1.6+power*5:0;
    uniforms.power.value=power;
    let n=0;
    for(const r of gates){
      const d=r.mark-distance;
      if(n===4 || d < -10 || d>30 || r.width)continue;
      const light=bars[n++];
      if(r.kind==='finish')light.set(d,.1,1,.64);
      else if(r.kind==='shifter'&&raceTime<r.lock)light.set(d,.68,.21,1);
      else if(r.charged)light.set(d,.12,.65,1.5);
      else if(r.needs==='jump')light.set(d,1,.33,.024);
      else light.set(d,1,.07,.2);
    }
    while(n<4)bars[n++].set(1000,0,0,0);
  }
  return {material,update};
}
