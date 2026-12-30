// Seconds and metres. Course coordinates are shared, each lane owns its crossing clock.
export const clamp=x=>Math.max(0,Math.min(1,x)), ease=x=>{x=clamp(x);return x*x*(3-2*x)};
export const speed=t=>t>0?25.2-19* Math.exp(-t/46):6.2;
export const travel=t=>t>0?25.2*t-19*46*(1-Math.exp(-t/46)):6.2*t;
export const lanes=[.71,-.71,-2.13,2.13], names=['Seven','GV','Goose-Black','jICE','xtina'];
export const FINISH=1500, SPACE=1.24, GAIN=.55, RADIUS=10.25;
export const raceLens={eye:[6,3.5,8.2], aim:[-.6,.3,0], halfWidth:.77};
const EPS=1e-8;

// Ground-plane intersection of the left frustum plane, allowing for a runner's
// silhouette. The horizontal field stays constant through phone rotation.
function exitDistance(lane) {
  const {eye:[x,y,z],aim:[tx,ty,tz],halfWidth:w}=raceLens;
  const dx=x-tx, dy=y-ty, dz=z-tz;
  const h=Math.hypot(dx,dz), len=Math.hypot(dx,dy,dz);
  for (let cm=0;cm<=1600;cm++) {
    const a=cm/100/RADIUS;
    const X=(RADIUS+lane)*Math.cos(a)-RADIUS-x;
    const Z=(RADIUS+lane)*Math.sin(a)-z;
    const Y=.9-.12*cm/100-y;
    const right=(dz*X-dx*Z)/h, depth=-(dx*X+dy*Y+dz*Z)/len;
    if(right+.42 < -w*depth) return cm/100;
  }
  throw Error('Race camera cannot see the trailing edge');
}
export const exits=lanes.map(exitDistance);
export function crossing(mark) {
  let t=mark/25.2;
  for(let i=0;i<6;i++)t+=(mark-travel(t))/speed(t);
  return t;
}

export class Runner {
  constructor(suit,race=false) {
    Object.assign(this,{suit,race,points:0,hits:0,streak:0,peak:0,moved:-10,struck:-10,
      scored:-10,eliminated:-1,move:'run',nextTime:Infinity,index:1,offset:0,delta:0,
      shifted:-10,boosted:-10,boostEnd:-10,landAt:-10,fall:-10,returnAt:-10,boostAt:Infinity,plan:Infinity});
  }
  get alive(){return this.eliminated<0}
  air(t) {
    if(this.move!=='jump') return 0;
    const u=clamp((t-this.moved)/.49);
    if(this.boosted>=this.moved && t>=this.boosted){
      const b=clamp((t-this.boosted)/(this.boostEnd-this.boosted));
      return (1-b)*(this.lift+3.3*b);
    }
    return 4*u*(1-u);
  }
  low(t){return this.move==='duck'?ease((t-this.moved)/.072)*(1-ease((t-this.moved-.394)/.105)):0}
  setback(t) {
    const u=clamp((t-this.shifted)/(this.delta<-2 ? .5:.234));
    return -(this.offset-this.delta*(1-ease(u)));
  }
  shift(delta,t){this.delta=delta;this.offset+=delta;this.shifted=t}
  act(move,t) {
    if(!this.alive || t<this.returnAt || t<this.landAt || t<this.boostEnd-.09 ||
        t-this.moved<(this.move==='jump' ? .345:.145)) return false;
    this.move=move;
    this.moved=t;
    return true;
  }
}

export class Game {
  constructor(){this.mode='knockout';this.chosen=0;this.serial=0;this.phase='hangar';this.reset()}
  reset(){
    this.now=this.distance=this.passed=this.chase=this.velocity=0;
    this.events=[];this.gates=[];this.winners=[];this.reason='';
    this.race=this.mode==='race';
    this.runners=Array.from({length:this.mode==='solo'?1:4},(_,i)=>new Runner((this.chosen+i)%5,this.race));
    this.active=this.runners.length;
    this.last='run';this.repeated=0;this.lastCharged=0;this.special=0;
    this.nextSpecial=this.mode==='practice'?2:5;
  }
  roll(key){let n=this[key]>>>0;n^=n<<13;n^=n>>>17;n^=n<<5;this[key]=n>>>0;return (n>>>8)/16777216}
  begin(seed=0){
    this.reset();
    this.layout=(seed||0x96542b37+(++this.serial)*3019)>>>0;
    this.brains=(this.layout^0x63a28d41)>>>0||2;
    this.now=-3;this.distance=travel(this.now);this.phase='countdown';
    this.extend();
    this.runners.forEach((_,i)=>this.plan(i));
    this.emit('ready');
  }
  emit(type,i=0){this.events.push({type,i})}
  get target(){return this.runners[0].gate}
  position(p){return this.distance-p.setback(this.now)}
  get leader(){
    let lead=-Infinity;
    for(const p of this.runners)if(p.alive)lead=Math.max(lead,this.position(p));
    return lead;
  }
  get view(){return this.race?this.leader:this.distance-this.chase*.65}
  rank(p){return 1+this.runners.filter(q=>q.alive&&this.position(q)>this.position(p)+EPS).length}
  extend(){
    // Keep the course bounded even on a long practice run.
    const first=Math.min(...this.runners.filter(p=>p.alive).map(p=>p.index));
    while(this.gates.length && this.gates[0].index<first-3)this.gates.shift();
    const last=Math.max(...this.runners.filter(p=>p.alive).map(p=>p.index));
    while((this.gates.at(-1)?.index||0)<last+5){
      const prev=this.gates.at(-1);
      if(prev?.kind==='finish')break;
      const index=(prev?.index||0)+1;
      let kind='rod';
      if(index===this.nextSpecial){
        kind=['shifter','rift','double','shifter','double','rift'][this.special++%6];
        this.nextSpecial+=this.mode==='practice'?2:this.special===1?2:this.special===2?3:3+Math.floor(3*this.roll('layout'));
      }
      const rift=kind==='rift'||kind==='double';
      const jitter=this.roll('layout'),spacing=this.roll('layout');
      let gap=index===1?10.3:index<=4?8.4+1.12*jitter:spacing<.36?8.2+1.35*jitter:9.55+4.77*jitter;
      const v=speed(prev?.at||0);
      // Leave a complete input window after each landing, including a delayed return.
      const minSeconds=prev?.width ? 1.24 : (kind==='shifter'||rift) ? .91 : .63;
      gap=Math.max(gap,v*minSeconds+GAIN);
      let mark=(prev?.mark||0)+gap;
      if(this.race && mark>FINISH-(rift?23:13)) {
        this.gates.push({index,kind:'finish',mark:FINISH,at:crossing(FINISH),width:0});
        break;
      }
      let needs=this.roll('layout')<.5?'jump':'duck';
      if(index<=4)needs=index===1||index===4?'jump':'duck';
      else if(this.repeated>=3)needs=this.last==='jump'?'duck':'jump';
      if(rift)needs='jump';
      this.repeated=needs===this.last?this.repeated+1:1;this.last=needs;
      const charged=kind==='rod'&&(index===3||(index>=6&&index-this.lastCharged>=3&&this.roll('layout')<.21));
      if(charged)this.lastCharged=index;
      const at=crossing(mark);
      const width=rift?speed(at)*(kind==='double' ? .39:.18):0;
      this.gates.push({index,mark,at,needs,kind,charged,width,lock:Infinity});
    }
  }
  plan(i){
    const p=this.runners[i],r=this.gates[p.index-this.gates[0].index];
    p.gate=r;
    p.nextTime=crossing(r.mark-p.offset);
    p.warned=p.scanning=p.inGap=false;
    p.boostAt=p.plan=Infinity;
    if(r.kind==='shifter')r.lock=Math.min(r.lock,p.nextTime-.48);
    if(!i||r.kind==='finish')return;
    const load=clamp((speed(p.nextTime)-6.2)/19);
    const noise=(this.roll('brains')+this.roll('brains')-1)*(.12+.16*load);
    let err=.04+[0,.13,.18,.16][i]*load+(r.kind!=='rod' ? .055:0);
    if(p.nextTime-p.struck<1.7)err*=.55;
    p.intention=this.roll('brains')<err?(r.needs==='jump'?'duck':'jump'):r.needs;
    p.plan=Math.max(p.returnAt+.055,this.now+.04,p.nextTime-([0,.195,.24,.215][i]+noise*(r.width ? .56:1)));
    if(r.kind==='double'&&p.intention==='jump'&&this.roll('brains')>.04+load*.08)p.boostAt=p.plan+.22;
  }
  act(i,m,t){
    const p=this.runners[i];
    if(!p.alive||t<p.returnAt)return;
    const age=t-p.moved;
    if(m==='jump' && p.gate.kind==='double' && p.move==='jump' &&
       age>=.05 && age<.48 && p.boosted<p.moved && p.nextTime-t<=.32){
      p.lift=p.air(t);p.boosted=t;
      // A quick pair of swipes should carry through the far lip, too.
      p.boostEnd=Math.max(t+.5,crossing(p.gate.mark+p.gate.width-p.offset)+.04);
      this.emit('boost',i);return;
    }
    if(!p.inGap && p.act(m,t))this.emit(m,i);
  }
  action(m){if(this.phase==='race')this.act(0,m,this.now)}
  eliminate(i) {
    const p=this.runners[i];
    if(!p.alive)return;
    p.eliminated=this.now;this.active--;this.emit('out',i);
  }
  judge(i) {
    const p=this.runners[i],r=p.gate,t=this.now;
    if(r.kind==='finish'){this.winners.push(i);return}
    let clear=r.needs==='jump'?p.air(t)>=.385:p.low(t)>=.49;
    if(r.width){
      const boosted=p.boosted>=p.moved && p.move==='jump';
      const landing=boosted?p.boostEnd:p.moved+.49;
      const farSide=crossing(r.mark+r.width-p.offset);
      if(!p.inGap && r.kind==='double' && p.air(t)>.075){
        p.inGap=true;
        p.nextTime=t+.18;
        if(!boosted)this.emit('boostNow',i);
        return;
      }
      clear=p.air(t)>.075 && (r.kind!=='double'||(p.inGap&&boosted)) && landing>=farSide-.025;
      if(clear)p.landAt=farSide;
    }
    if(clear){
      p.points++;p.peak=Math.max(p.peak,++p.streak);p.scored=t;
      if(this.race)p.shift(GAIN,t);
      this.emit('clear',i);
    } else {
      p.streak=0;p.struck=t;p.hits++;p.charged=r.charged;
      p.shift(-SPACE*(r.width?3:1),t);
      if(r.width){
        p.fall=t;p.boostEnd=-10;p.fallMark=r.mark+r.width*(p.inGap ? .52:.1);
        p.returnAt=Math.max(t+.58,crossing(r.mark+r.width+.65-p.offset));
        p.returning=true;p.move='run';this.emit('fall',i);
      }else this.emit(r.charged?'shock':'hit',i);
      if(!this.race&&p.hits>=7)this.eliminate(i);
    }
    p.index++;
    if(i===0)this.passed++;
    if(p.alive)this.plan(i);
  }
  finish(reason){this.reason=reason;this.phase='finish';this.emit('end')}
  advance(to) {
    const dt=to-this.now;
    this.now=to;this.distance=travel(to);
    if(!this.race){
      const target=Math.max(0,...this.runners.map(p=>p.setback(to)*(p.alive?1:1-ease((to-p.eliminated-.24)/1.55))));
      const w=target<this.chase?5.3:8.6, delta=this.chase-target, drift=(this.velocity+w*delta)*dt, decay=Math.exp(-w*dt);
      this.chase=target+(delta+drift)*decay;this.velocity=(this.velocity-w*drift)*decay;
    }
  }
  step(dt){
    if(this.phase!=='race'&&this.phase!=='countdown')return;
    const end=this.now+dt;
    if(this.phase==='countdown'){
      for(let i=-2;i<0;i++)if(this.now<i&&end>=i)this.emit('ready');
      if(end<0){this.now=end;this.distance=travel(end);return}
      this.now=0;this.distance=0;this.phase='race';this.emit('start');
    }
    while(this.phase==='race'&&this.now<end){
      let next=Infinity;
      for(const p of this.runners)if(p.alive && p.nextTime<next)next=p.nextTime;
      this.advance(Math.min(end,next,this.now+1/120));
      const t=this.now;
      let crossed=false;
      for(let i=0;i<this.runners.length;i++){
        const p=this.runners[i];
        if(!p.alive)continue;
        const r=p.gate;
        if(p.returning && t>=p.returnAt){p.returning=false;this.emit('respawn',i)}
        if(!i&&!p.warned&&t>=p.returnAt){
          if(r.kind==='shifter'&&t<r.lock&&!p.scanning&&p.nextTime-t<=.86){p.scanning=true;this.emit('scan')}
          if(p.nextTime-t<=(r.kind==='finish'?1:.48)){
            p.warned=true;
            this.emit(r.kind==='finish'?'summit':r.width?r.kind:r.needs==='jump'?'warnJump':'warnDuck');
          }
        }
        if(p.plan<=t){this.act(i,p.intention,p.plan);p.plan=Infinity}
        if(p.boostAt<=t){this.act(i,'jump',p.boostAt);p.boostAt=Infinity}
        if(p.nextTime<=t+EPS){this.judge(i);crossed=true}
      }
      if(this.winners.length){this.finish('summit');break}
      if(this.race){
        const leader=this.leader;
        this.runners.forEach((p,i)=>{
          if(p.alive && leader-this.position(p)>=exits[i])this.eliminate(i);
        });
      }
      if(!this.runners[0].alive){this.finish(this.race?'trailing':'hits');break}
      if(this.mode==='knockout'&&this.active===1){this.finish('survivor');break}
      if(crossed)this.extend();
    }
  }
}
