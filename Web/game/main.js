import * as T from 'three';
import {GLTFLoader} from 'three/addons/loaders/GLTFLoader.js';
import {Game,lanes,names,speed,clamp,FINISH,exits,raceLens} from './core.js';
import {RunAudio,defaults} from './audio.js';
import {buildArena} from './arena.js';
import {buildGates} from './gates.js';
import {colors,createActor} from './actors.js';
import {bindSwipes} from './swipes.js';
import {fitScreen,immersive,displayController} from './display.js';
import {finalStretch,sprintPower,photoDuration,RaceCamera,edgeRoom,mobileResolutionScale} from './race-presentation.js';
import {buildRaceEffects} from './race-effects.js';
import './style.css';

const $ = id => document.getElementById(id);
const game = new Game();
const mobile = matchMedia('(pointer:coarse)').matches;
const reducedMotion = matchMedia('(prefers-reduced-motion: reduce)');
let renderer;
function fail(message) {
  $('error').hidden=false;
  $('error').textContent=message;
}
try {
  renderer = new T.WebGLRenderer({canvas:$('world'),antialias:true,powerPreference:'high-performance'});
} catch (error) {
  fail('TORX needs WebGL 2. Try opening the game in Safari, Chrome or Edge.');
  throw error;
}
renderer.toneMapping = T.ACESFilmicToneMapping;
renderer.toneMappingExposure = 1.19;
const scene = new T.Scene();
scene.background = new T.Color(0x081623);
scene.fog = new T.FogExp2(0x112633,.031);
const camera = new T.PerspectiveCamera(49,1,.08,115);
const syncSize=fitScreen(renderer,camera,mobile);
scene.add(new T.HemisphereLight(0xd2eeff,0x66708c,1.78));
const key = new T.DirectionalLight(0xffeedb,2.5);
key.position.set(5,8,4);
const rim = new T.DirectionalLight(0x83e4ff,2.05);
rim.position.set(-5,4,-7);
const fill = new T.PointLight(0xffbd8a,12,8,2);
fill.position.set(1,2.6,-2.4);
scene.add(key,rim,fill);
const {environment,deckAt} = buildArena(scene,renderer.capabilities.getMaxAnisotropy(),mobile);
const drawGates = buildGates(scene);
const effects = buildRaceEffects(scene,deckAt,mobile);
const actors = new Map();
const base = new T.Vector3();
let ready=false, menuMode='race', pausedPhase='race', preferFull=true;
let lastFrame=performance.now(),clock=0,cueUntil=0;
const follow=new RaceCamera();
let photoAge=null;
let shakeStart=-10, shakeStrength=0, nextHud=0;
let resolutionScale=1, averageFrame=1/60, sampleSeconds=0;
const audio=new RunAudio();
function showCue(t,c,d=.5){$('cue').textContent=t;$('cue').style.color=c;cueUntil=game.now+d}
const cues={
  warnJump:['↑ JUMP','#ffd073'],warnDuck:['↓ DUCK','#ff6688'],scan:['SHIFTING','#d09aff',.38],
  rift:['↑ RIFT','#ffc253'],double:['↑↑ DOUBLE RIFT','#76f6ff',.67],
  boostNow:['↑ AGAIN','#79f6ff',.2],boost:['BOOST','#7ffaff',.32],
  hit:['IMPACT','#ff5674',.35],shock:['IMPACT','#ff5674',.35],
  fall:['FALL  −3','#ff6b84',.55],respawn:['BACK IN','#91fff3',.23],
  clear:['CLEAR','#71ffd7',.24],summit:['SUMMIT','#71ffd7',.92]
};
function events(){
  for(const {i,type} of game.events){
    audio.event(type,i,game);
    const runner=game.runners[i];
    const mark=type==='fall'?runner.fallMark:game.position(runner);
    effects.event(type,clock,mark,game.mode==='solo'?0:lanes[i]);
    if(i!==0)continue;
    if(type==='end'){finish();continue}
    if(cues[type])showCue(...cues[type]);
    if(['hit','shock','fall','boost'].includes(type)){
      shakeStart=clock;
      shakeStrength=type==='fall'||type==='shock' ? .013 : .007;
      if(type!=='boost')navigator.vibrate?.(45);
    }
  }
  game.events.length=0;
}

function render(dt) {
  const menu=game.phase==='hangar', tall=camera.aspect<=1;
  const race=!menu && game.race;
  const leader=race ? game.leader : 0;
  const lead=race ? follow.update(leader-game.distance,dt,edgeRoom(game,leader)) : 0;
  const view=menu ? clock*2.75 : race ? game.distance+lead : game.view;
  const intensity=race ? finalStretch(leader) : 0;
  const motion=!reducedMotion.matches;
  fill.intensity = menu ? 12 : 3;
  key.position.set(5,8,menu?2:4);
  rim.position.set(-5,4,menu?5:-7);
  rim.intensity=menu?2.35:2.3+.85*intensity;
  const spark=environment(clock,view,game.gates,intensity,motion,menu,game.now);
  if(spark&&game.phase==='race')audio.play('arc',.068,1.31,.59);
  if (menu) {
    // Frame the selected runner from the front, clear of the setup controls.
    camera.fov=tall?65:49;
    const d=tall ? 3.38 : 2.65;
    camera.position.set(.71+d*.31,1.15,-d*.95);
    camera.lookAt(.71,.91,0);
    const w=$('world').clientWidth,h=$('world').clientHeight;
    camera.setViewOffset(w,h,-w*(tall ? .1 : .205),tall ? h*.175 : 0,w,h);
  } else {
    if (camera.view?.enabled) camera.clearViewOffset();
    const fov=camera.fov;
    if(race){
      camera.fov=2*Math.atan(raceLens.halfWidth/camera.aspect)*180/Math.PI;
      camera.position.set(...raceLens.eye);
      camera.lookAt(...raceLens.aim);
    } else {
      camera.fov=tall?65:49;
      const spread=clamp(game.chase/7.44), dist=(tall ? 1.35 : 1)*(1+.045*Math.max(0,game.chase-7.44));
      camera.position.set(4.84*dist,(3.29+1.67*spread)*dist,(6.12+2.28*spread)*dist);
      camera.lookAt(-.53,1.02-.12*spread,-1.28-.39*spread);
    }
    if(camera.fov!==fov)camera.updateProjectionMatrix();
    const age=clock-shakeStart;
    if(motion && !race && age<.29){
      camera.rotateZ(Math.sin(age*39)*shakeStrength*(1-age/.29)**2);
    }
  }
  game.runners.forEach((p,i)=>{
    if (menu && i) return;
    const s=menu ? 0 : (game.now<p.returnAt ? p.fallMark : game.position(p))-view;
    deckAt(s,menu ? .71 : game.mode==='solo' ? 0 : lanes[i],.025,base);
    actors.get(p.suit)?.update(p,game,clock,base,s/10.25,i);
  });
  drawGates(game,view,deckAt,intensity,motion);
  if(!menu){
    const photo=game.reason==='summit';
    effects.draw(clock+(photoAge??0),view,photo?0:intensity,motion,race&&!photo?sprintPower(leader):0);
  }
  renderer.render(scene,camera);
}

function setText(el,value) {
  if (el.textContent!==value) el.textContent=value;
}
function roster() {
  const rows=game.mode==='solo' ? [] : game.runners.map(p=>{
    const row=document.createElement('div');
    row.className=p===game.runners[0]?'r mine':'r';
    row.style.setProperty('--c',colors[p.suit]);
    return row;
  });
  $('roster').replaceChildren(...rows);
}
function ui() {
  const p=game.runners[0];
  const metres=clamp(game.position(p)/FINISH);
  const leader=game.race ? game.leader : 0;
  if(game.race){
    $('progress').style.transform='scaleX('+metres+')';
    const sprint=leader>=FINISH-250;
    setText($('modeLabel'),sprint?'Sprint':'Race');
    $('modeLabel').classList.toggle('sprint',sprint);
    $('course').classList.toggle('final-stretch',leader>=FINISH*2/3);
    $('danger').hidden=!p.alive || leader-game.position(p)<exits[0]*.71;
    setText($('score'),p.alive?game.rank(p)+' / 4':'OUT');
    setText($('hits'),Math.round((1-metres)*FINISH)+' m');
  } else {
    setText($('score'),String(p.points).padStart(2,'0'));
    setText($('hits'),p.hits+' / 7');
  }
  setText($('speed'),speed(game.now).toFixed(1));
  setText($('count'),game.phase==='countdown' ? String(Math.ceil(-game.now)) : game.now<.45 ? 'GO' : '');
  if(game.now>cueUntil || game.phase==='finish' ||
     ($('cue').textContent==='SHIFTING' && game.now>=game.target?.lock))setText($('cue'),'');
  if(game.mode!=='solo') game.runners.forEach((r,i)=>{
    const row=$('roster').children[i];
    row.classList.toggle('out',!r.alive);
    const gap=game.race ? leader-game.position(r) : 0;
    const place=game.race ? gap<.05?'LEAD':'−'+gap.toFixed(1)+' m' : r.hits+'/7';
    row.style.order=r.alive ? game.rank(r) : 5;
    setText(row,(i===0?'YOU · ':'')+names[r.suit]+'  '+(r.alive?place:'OUT'));
  });
}
function frame(time) {
  const elapsed=Math.max(0,(time-lastFrame)/1000);
  const dt=Math.min(.1,elapsed);
  lastFrame=time;
  const resized=syncSize(resolutionScale);
  if(game.phase!=='paused' && game.phase!=='finish') {
    clock+=dt;
    if(ready && game.phase!=='hangar') {
      if(mobile && game.phase==='race'){
        averageFrame+=(Math.min(elapsed,.085)-averageFrame)*-Math.expm1(-dt/.65);
        sampleSeconds+=dt;
        if(sampleSeconds>=2){
          sampleSeconds=0;
          resolutionScale=mobileResolutionScale(resolutionScale,averageFrame);
        }
      }
      game.step(dt);
      events();
      audio.update(game);
      if(clock>=nextHud || game.phase==='finish'){
        ui();
        nextHud=clock+.05;
      }
    }
    render(dt);
  } else if(photoAge!==null){
    // The racing clock is stopped. Advance the fireworks alone.
    photoAge+=dt;
    render(0);
    if(photoAge>=photoDuration || reducedMotion.matches)showResult();
  } else if (resized) render(0);
  requestAnimationFrame(frame);
}
function hideActors() {
  actors.forEach(a=>a.hide());
}
function start() {
  if(!ready) return;
  audio.start();
  if(preferFull) void immersive();
  cancelSwipe();
  hideActors();
  game.mode=menuMode;
  game.begin();
  follow.reset();
  photoAge=null;
  $('pause').hidden=false;
  $('modeLabel').classList.remove('sprint');
  $('overlay').classList.remove('summit');
  lastFrame=performance.now();
  nextHud=clock;
  shakeStart=-10;
  sampleSeconds=0;
  averageFrame=1/60;
  effects.reset();
  roster();
  $('scoreTitle').textContent=game.race?'Place':'Clears';
  $('hitTitle').textContent=game.race?'To go':'Hits';
  $('course').hidden=!game.race;
  $('danger').hidden=true;
  ui();
  $('menu').hidden=$('overlay').hidden=true;
  $('hud').hidden=false;
  if(!game.race)$('modeLabel').textContent=menuMode.toUpperCase();
  $('cue').textContent='';
  $('start').blur();
}
function finish() {
  $('pause').hidden=true;
  if(game.reason==='summit' && !reducedMotion.matches){
    photoAge=0;
    effects.celebrate(clock);
    return;
  }
  showResult();
}
function showResult(){
  photoAge=null;
  effects.reset();
  $('overlay').classList.toggle('summit',game.reason==='summit');
  $('overlay').hidden=false;
  $('result').textContent=game.runners[0].alive?'Victory':'Run complete';
  $('resultDetail').textContent=game.runners[0].points+' clears · '+game.runners[0].peak+' best streak';
  if(game.race){
    const win=game.winners.includes(0);
    const who=game.winners.map(i=>i===0?'You':names[game.runners[i].suit]).join(' & ');
    $('result').textContent=game.reason==='trailing'?'Off screen':win?(game.winners.length>1?'Photo finish':'Victory'):'Race over';
    if(game.reason==='trailing'){
      $('resultDetail').textContent=Math.floor(game.position(game.runners[0]))+' m reached · '+game.runners[0].points+' clears';
    }else{
      $('finishTime').textContent=game.now.toFixed(2)+' s';
      $('resultDetail').textContent=(win?'':who+' won · ')+game.runners[0].points+' clears · '+game.runners[0].peak+' best streak';
    }
  }
  $('resume').hidden=true;
}
function pause() {
  if(game.phase!=='race'&&game.phase!=='countdown') return;
  cancelSwipe();
  pausedPhase=game.phase;
  audio.pause();
  game.phase='paused';
  $('overlay').hidden=false;
  $('result').textContent='Paused';
  $('resultDetail').textContent='Amber or Rift · Jump once. Pink · Duck. Double Rift · Jump twice. Wait for purple Shifters to lock.';
  $('resume').hidden=false;
}
function resume() {
  if(game.phase!=='paused') return;
  audio.resume();
  if(preferFull) void immersive();
  game.phase=pausedPhase;
  lastFrame=performance.now();
  $('overlay').hidden=true;
}
function previewRunner() {
  hideActors();
  effects.reset();
  game.reset();
  $('character').textContent=names[game.chosen];
  $('character').style.setProperty('--suit',colors[game.chosen]);
  portraits.forEach((button,i)=>button.setAttribute('aria-pressed',String(i===game.chosen)));
}
$('start').onclick=$('retry').onclick=start;
$('pause').onclick=pause;
// A tap right after a swipe can deliver pointerup without a synthesized
// click. Pause is idempotent, and releasing outside the button cancels it.
$('pause').onpointerup=e=>{
  if(e.pointerType==='touch' && document.elementFromPoint(e.clientX,e.clientY)===e.currentTarget)pause();
};
$('resume').onclick=resume;
$('back').onclick=()=>{
  audio.stop();
  game.phase='hangar';
  previewRunner();
  $('overlay').hidden=$('hud').hidden=true;
  $('menu').hidden=false;
};
const rules = {
  race:'Reach the 1,500 m summit first. Stay on screen to survive.',
  knockout:'Last runner standing wins. Seven hits and you’re out.',
  solo:'Run alone. Clear as many gates as you can in seven hits.',
  practice:'Train on frequent Rifts and Shifters with three rivals.'
};
const modes=document.querySelectorAll('[data-mode]');
modes.forEach(b=>b.onclick=()=>{
  menuMode=b.dataset.mode;
  modes.forEach(x=>x.setAttribute('aria-pressed',String(x===b)));
  $('rules').textContent=rules[menuMode];
});
const portraits=names.map((name,i)=>{
  const button=document.createElement('button');
  button.setAttribute('aria-label',name);
  button.setAttribute('aria-pressed',String(i===game.chosen));
  button.style.setProperty('--accent',colors[i]);
  button.disabled=true;
  button.onclick=()=>{game.chosen=i;previewRunner()};
  $('portraits').append(button);
  return button;
});
$('controls').textContent=mobile ? 'Swipe ↑ to jump · ↓ to duck · ↑ twice for Double Rifts' : '↑ Jump  ·  ↓ Duck  ·  ↑ twice for Double Rifts  ·  P Pause';
const display=displayController();
const isApple=/iPhone|iPod|iPad/.test(navigator.userAgent) ||
  (navigator.platform==='MacIntel' && navigator.maxTouchPoints>1);
function updateScreenUI(){
  $('install').hidden=!isApple || display.installed() || display.active();
  $('screen').hidden=!display.supported() || (display.installed() && !display.active());
  $('screen').textContent=display.active()?'Exit fullscreen':'Fullscreen';
}
$('screen').onclick=()=>{
  preferFull=!display.active();
  if(preferFull) void immersive();
  else {try {screen.orientation?.unlock?.()} catch {} void display.exit();}
};
updateScreenUI();
const cancelSwipe=bindSwipes($('world'),()=>game.phase==='race',m=>game.action(m),()=>$('world').clientHeight);
const mixer=$('mixer');
function refreshMix(){
  for(const input of mixer.querySelectorAll('input')){
    input.value=audio.mix[input.name];
    input.nextElementSibling.value=input.value+'%';
  }
  $('mute').textContent=audio.mix.muted?'Unmute':'Mute all';
  $('openMix').classList.toggle('silent',audio.mix.muted||!audio.mix.master);
}
function toggleMute(){
  audio.mix.muted=!audio.mix.muted;
  audio.save();
  refreshMix();
}
refreshMix();
$('openMix').onclick=$('pauseMix').onclick=()=>{
  mixer.showModal();
  if(game.phase==='hangar')audio.start(true);
};
mixer.onclose=()=>{if(audio.preview)audio.stop()};
$('mute').onclick=toggleMute;
$('resetMix').onclick=()=>{
  Object.assign(audio.mix,defaults);
  audio.save();
  refreshMix();
};
mixer.oninput=({target})=>{
  audio.mix[target.name]=target.valueAsNumber;
  audio.save();
  refreshMix();
};
mixer.onchange=({target})=>{
  if(!audio.preview)return;
  if(target.name==='cues')audio.play(4,.47,1,0,true);
  if(target.name==='effects')audio.play('land',.29);
};
addEventListener('keydown',e=>{
  if(e.code==='KeyM'&&!e.repeat&&!e.ctrlKey&&!e.metaKey&&!e.altKey)toggleMute();
  if(mixer.open)return;
  if(e.repeat) { if(game.phase==='race') e.preventDefault(); return; }
  if(e.code==='Escape' || e.code==='KeyP') {
    game.phase==='paused'?resume():pause();
  } else if(game.phase==='race' && ['ArrowUp','ArrowDown','Space','KeyW','KeyS'].includes(e.code)) {
    e.preventDefault();
    game.action(['ArrowUp','Space','KeyW'].includes(e.code)?'jump':'duck');
  }
});
function leaveGame(){
  pause();
  if(game.phase!=='paused')audio.stop();
  if(mixer.open)mixer.close();
}
document.addEventListener('visibilitychange',()=>{if(document.hidden)leaveGame()});
addEventListener('pagehide',leaveGame);
for (const type of ['fullscreenchange','webkitfullscreenchange']) {
  document.addEventListener(type,()=>{
    updateScreenUI();
    if(!document.fullscreenElement && !document.webkitFullscreenElement) pause();
  });
}
const loader=new GLTFLoader();
async function loadRunner(i) {
  const path='/rigs/'+names[i];
  const [asset,lod]=await Promise.all([
    loader.loadAsync(path+'.glb'),
    mobile ? fetch(path+'.lod').then(r=>r.ok?r.arrayBuffer():null).catch(()=>null) : null
  ]);
  const actor=createActor(asset,i,scene,lod);
  actors.set(i,actor);
  const image=actor.portrait;
  const canvas=document.createElement('canvas');
  canvas.width=image.width;canvas.height=image.height;
  canvas.getContext('2d').drawImage(image,0,0);
  portraits[i].append(canvas);
  portraits[i].disabled=false;
  $('start').textContent='Loading '+actors.size+' / '+names.length;
}
async function boot() {
  await loadRunner(0);
  audio.prepare();
  await Promise.all(names.slice(1).map((_,i)=>loadRunner(i+1)));
  ready=true;
  $('start').disabled=false;
  $('start').textContent='Start run';
}
boot().catch(e=>fail('Unable to load the runners. Reload to retry. '+e.message));
requestAnimationFrame(frame);
