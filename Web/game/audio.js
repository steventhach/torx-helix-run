import {banks} from './audio-bank.js';
import {clamp,lanes,speed} from './core.js';
import {strideAt} from './visual.js';
import {sprintPower} from './race-presentation.js';

export const defaults={master:90,music:73,effects:88,cues:95,muted:false};
const key='torx.mix.1';
export function settings(raw){
  const mix={...defaults};
  try{
    const saved=JSON.parse(raw);
    for(const name in mix){
      const value=saved?.[name];
      if(name==='muted')mix.muted=value===true;
      else if(Number.isFinite(value))mix[name]=Math.round(100*clamp(value/100));
    }
  }catch{}
  return mix;
}

// Each bus has a user fader. Automation is upstream so a warning or restart
// can never undo a mute. Round the last few dB of a simultaneous impact.
export function ceiling(x){
  const a=Math.abs(x);
  return a<=.75?x:Math.sign(x)*(.75+.14*Math.tanh((a-.75)/.14));
}
function route(ctx,out,level=1){
  const node=ctx.createGain();
  node.gain.value=level;
  node.connect(out);
  return node;
}
function glide(param,value,t,tau=.03){
  param.cancelScheduledValues(t);
  param.setTargetAtTime(value,t,tau);
}
const variants={jump:[2,22],duck:[3,23],hit:[7,24],land:[20,21],rush:[25,26],
  arc:[11,33,34],shock:[29,35,36],boot:[12,15,13,18,16,19,14,17]};

export class RunAudio {
  constructor(){
    let raw;
    try{raw=localStorage.getItem(key)}catch{}
    this.mix=settings(raw);
    this.buffers={};
    this.loading={};
    this.decoding=new Set();
    this.voices=new Set();
    this.indices={};
    this.live=false;
  }
  prepare(){
    for(const name of ['cues','action','hall','air']){
      if(this.buffers[name]||this.loading[name])continue;
      this.loading[name]=fetch('/audio/'+name+'.wav').then(r=>{
        if(!r.ok)throw Error(name);
        return r.arrayBuffer();
      }).catch(()=>{delete this.loading[name]});
    }
  }
  async decode(name){
    if(this.decoding.has(name))return;
    this.decoding.add(name);
    const data=await this.loading[name];
    try{
      if(!data)return;
      this.buffers[name]=await this.ctx.decodeAudioData(data);
      if(name==='hall'||name==='air'){
        const loop=this.ctx.createBufferSource();
        loop.buffer=this.buffers[name];
        loop.loop=true;
        loop.connect(this[name]);
        loop.start();
        if(name==='air')this.wind=loop;
      }
      if(name==='cues' && this.live && this.waitReady!=null && this.ctx.currentTime-this.waitReady<.28){
        this.play(0,.35,1,0,true);
      }
    }catch{}finally{
      delete this.loading[name];
      this.decoding.delete(name);
    }
  }
  init(){
    const ctx=this.ctx=new AudioContext({latencyHint:'interactive'});
    const limiter=ctx.createWaveShaper();
    limiter.curve=Float32Array.from({length:4097},(_,i)=>ceiling(i/2048-1));
    limiter.connect(ctx.destination);
    // Fixed +1.94 dB trim before the ceiling, separate from user faders.
    const master=route(ctx,route(ctx,limiter,1.25),0);
    const music=route(ctx,master),effects=route(ctx,master),cues=route(ctx,master);
    this.buses={master,music,effects,cues};
    this.apply();
    this.hall=route(ctx,effects,0);
    this.air=route(ctx,effects,0);
    this.action=route(ctx,effects);
    // Two short, dark reflections for steel and boots. Keep warnings dry.
    const wall=ctx.createBiquadFilter();
    wall.frequency.value=3000;
    this.action.connect(wall);
    for(const [seconds,side,gain] of [[.049,-.68,.105],[.084,.65,.065]]){
      const delay=ctx.createDelay(.1),pan=ctx.createStereoPanner();
      delay.delayTime.value=seconds;
      pan.pan.value=side;
      wall.connect(delay).connect(pan).connect(route(ctx,effects,gain));
    }
    this.bed=route(ctx,music,0);
    this.duck=route(ctx,this.bed);
    const eq=ctx.createBiquadFilter();
    eq.type='peaking';
    eq.frequency.value=2100;
    eq.Q.value=.85;
    eq.gain.value=-1.8;
    eq.connect(this.duck);
    // Streaming avoids allocating a full 14-minute stereo AudioBuffer.
    this.song=new Audio();
    this.song.loop=true;
    this.song.preload='metadata';
    ctx.createMediaElementSource(this.song).connect(eq);
  }
  apply(){
    if(!this.buses)return;
    for(const name in this.buses){
      const volume=name==='master'&&this.mix.muted?0:this.mix[name]/100;
      glide(this.buses[name].gain,volume,this.ctx.currentTime,.012);
    }
  }
  save(){
    try{localStorage.setItem(key,JSON.stringify(this.mix))}catch{}
    this.apply();
    this.stream();
  }
  stream(){
    if(!this.song)return;
    if(!this.live||this.paused||this.mix.muted||!this.mix.master||!this.mix.music){
      this.song.pause();
      return;
    }
    if(!this.song.src||this.song.error)this.song.src='/audio/helix.mp3';
    if(this.song.paused)this.song.play().catch(()=>{});
  }
  start(preview=false){
    this.stop();
    clearTimeout(this.sleep);
    try{
      if(!this.ctx)this.init();
      this.prepare();
      for(const name in this.loading)void this.decode(name);
      this.live=true;
      this.paused=false;
      this.preview=preview;
      this.lastStep=-1;
      this.flying=this.sprinting=false;
      this.nextMix=0;
      this.waitReady=null;
      const t=this.ctx.currentTime;
      glide(this.duck.gain,1,t,.02);
      glide(this.bed.gain,preview?.68:.44,t,.2);
      glide(this.hall.gain,.123,t,.15);
      this.resume();
    }catch{this.live=false}
  }
  resume(){
    if(!this.live)return;
    this.paused=false;
    this.ctx.resume().catch(()=>{});
    this.stream();
  }
  pause(){
    if(!this.live)return;
    this.paused=true;
    this.song.pause();
    this.ctx.suspend().catch(()=>{});
  }
  stop(){
    clearTimeout(this.tail);
    clearTimeout(this.sleep);
    this.live=false;
    if(!this.ctx)return;
    this.song?.pause();
    for(const voice of this.voices)voice.stop();
    this.voices.clear();
    for(const bus of [this.bed,this.air,this.hall]){
      if(bus)glide(bus.gain,0,this.ctx.currentTime,.015);
    }
    // Let the two reflections decay before parking the looping sources.
    this.sleep=setTimeout(()=>this.ctx.suspend().catch(()=>{}),150);
  }
  dip(level,hold){
    const t=this.ctx.currentTime;
    const gain=this.duck.gain;
    glide(gain,level,t,.018);
    gain.setTargetAtTime(1,t+hold,.125);
  }
  play(id,level,rate=1,pan=0,cue=false){
    if(!this.live||this.paused||this.mix.muted||!this.mix.master)return;
    if(typeof id==='string'){
      const list=variants[id],n=this.indices[id]||0;
      this.indices[id]=(n+1)%list.length;
      id=list[n];
    }
    const name=banks.cues[id]?'cues':'action', buffer=this.buffers[name];
    if(!buffer){
      if(id===0)this.waitReady=this.ctx.currentTime;
      return;
    }
    if(this.voices.size>=(cue?22:16))return;
    const ctx=this.ctx,source=ctx.createBufferSource();
    source.buffer=buffer;
    source.playbackRate.value=rate;
    const amp=route(ctx,cue?this.buses.cues:this.action,level);
    if(pan){
      const p=ctx.createStereoPanner();
      p.pan.value=pan;
      source.connect(p).connect(amp);
    }else source.connect(amp);
    const [offset,length]=banks[name][id];
    source.onended=()=>this.voices.delete(source);
    this.voices.add(source);
    source.start(0,offset/48000,length/48000);
  }
  event(type,i,game){
    if(!this.live||this.paused)return;
    const p=game.runners[i];
    const pitch=1.025-.012*p.suit;
    if(i){
      // Only nearby rival impacts make it through. Never echo input cues.
      const gap=game.position(p)-game.position(game.runners[0]);
      const pan=Math.max(-.85,Math.min(.85,gap*.115-lanes[i]*.19));
      const level=1/(1+Math.abs(gap)*.23);
      if(type==='out')this.play(8,.185*level,pitch,pan);
      else if(type==='shock'||type==='hit'||type==='fall')
        this.play(type==='fall'?28:type,.094*level,pitch,pan);
      return;
    }
    switch(type){
      case 'ready':this.play(0,.35,1,0,true);break;
      case 'start':
        glide(this.bed.gain,.72,this.ctx.currentTime,.21);
        this.play(1,.48,1,0,true);break;
      case 'scan':this.play(27,.21,1.5,.34);break;
      case 'warnJump':case 'warnDuck':case 'rift':case 'double':
        this.dip(.72,.23);
        this.play(type==='warnDuck'?5:4,.47,type==='double'?1.23:1,0,true);
        if(p.gate?.charged)this.play('arc',.23,1,.39);
        if(type==='rift'||type==='double')this.play(10,.26,type==='double'?1.14:.91,.27);
        break;
      case 'boostNow':this.play(6,.45,1.45,0,true);break;
      case 'boost':this.play(27,.38,1.36);break;
      case 'jump':case 'duck':this.play(type,type==='jump'?.34:.26,pitch);break;
      case 'clear':this.play(6,.21,1+Math.min(10,p.streak)*.009);break;
      case 'fall':case 'hit':case 'shock':
        this.dip(.61,.17);
        this.play(type==='fall'?28:type,type==='shock'?.42:.51,pitch);
        break;
      case 'respawn':this.play(27,.37,1.22);break;
      case 'out':this.dip(.38,.66);this.play(8,.63);break;
      case 'summit':this.play(27,.39,.9);break;
      case 'end':{
        const win=game.race?game.winners.includes(0):p.alive;
        if(p.alive)this.play(9,.55,win?1:.84);
        if(win)this.play(1,.32,1.13);
        const t=this.ctx.currentTime;
        glide(this.air.gain,0,t,.15);
        glide(this.hall.gain,0,t,.44);
        glide(this.bed.gain,0,t,win?.86:.37);
        this.tail=setTimeout(()=>this.stop(),win?4200:2700);
        break;
      }
    }
  }
  update(game){
    if(!this.live||this.paused||game.phase!=='race')return;
    const p=game.runners[0],t=game.now, step=Math.floor(2*strideAt(game,p,0));
    const flying=p.air(t)>.025,pace=(speed(t)-6.2)/19;
    if(!flying&&!p.returning&&p.low(t)<.12&&t-p.struck>.265){
      if(this.flying)this.play('land',.29,1+.035*pace);
      else if(step!==this.lastStep)this.play('boot',.153+.045*pace,.95+.1*pace,step%2?.12:-.12);
    }
    this.lastStep=step;
    this.flying=flying;
    if(t<this.nextMix)return;
    this.nextMix=t+.06;
    const sprint=game.race?sprintPower(game.leader):0,now=this.ctx.currentTime;
    if(sprint>0&&!this.sprinting){
      this.sprinting=true;
      this.play('rush',.36,1.04,-.38);
    }
    glide(this.air.gain,.045+.098*pace+.091*sprint,now,.12);
    if(this.wind)glide(this.wind.playbackRate,.81+.43*pace+.1*sprint,now,.12);
    glide(this.bed.gain,.72+.085*sprint,now,.18);
  }
}
