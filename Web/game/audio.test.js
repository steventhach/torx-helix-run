import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {RunAudio,settings,defaults,ceiling} from './audio.js';
import {banks} from './audio-bank.js';
import {Game} from './core.js';

test('every original sound has one bank entry with valid PCM boundaries',()=>{
  const clips=[];
  for(const [name,bank] of Object.entries(banks)){
    const audio=readFileSync(new URL('./public/audio/'+name+'.wav',import.meta.url));
    assert.equal(audio.readUInt32LE(24),48000);
    let end=0;
    for(const [id,[offset,length]] of Object.entries(bank)){
      assert.ok(offset>=end&&length>0);
      end=offset+length;
      assert.ok(end*2+44<=audio.length);
      clips.push(Number(id));
    }
  }
  assert.deepEqual(clips.concat(30,31,32).sort((a,b)=>a-b),Array.from({length:37},(_,i)=>i));
  for(const name of ['hall','air']){
    const audio=readFileSync(new URL('./public/audio/'+name+'.wav',import.meta.url));
    assert.equal(audio.readUInt16LE(22),2);
    assert.equal(audio.readUInt32LE(40),audio.length-44);
  }
});

test('fader state survives zero values, old saves and invalid data',()=>{
  assert.deepEqual(settings('{'),defaults);
  assert.deepEqual(settings('{"master":0,"music":120,"effects":-1,"cues":"x","muted":true}'),
    {master:0,music:100,effects:0,cues:95,muted:true});
});

test('the output curve preserves quiet transients and rounds crowded peaks',()=>{
  for(let n=0;n<=2000;n++){
    const x=n/1000;
    if(x<=.75)assert.equal(ceiling(x),x);
    assert.ok(ceiling(x)<=.89);
    assert.ok(ceiling(x)>=ceiling(x-.001));
    assert.ok(ceiling(-x)===-ceiling(x));
  }
});

function scene(){
  const game=new Game();
  game.mode='race';
  game.begin();
  game.step(3);
  const audio=new RunAudio(),log=[];
  audio.live=true;
  audio.ctx={currentTime:0};
  audio.nextMix=Infinity;
  audio.play=(...args)=>log.push(args);
  audio.dip=()=>{};
  return {game,audio,log};
}
test('flight mutes boot contacts, then one landing plays at touchdown',()=>{
  const {game,audio,log}=scene();
  game.action('jump');
  for(let frame=0;frame<28;frame++){game.step(1/60);audio.update(game)}
  assert.equal(log.length,0);
  game.step(.04);audio.update(game);
  assert.deepEqual(log.map(x=>x[0]),['land']);
  for(let frame=0;frame<15;frame++){game.step(1/60);audio.update(game)}
  assert.deepEqual(log.map(x=>x[0]),['land','boot']);
});
test('rival warnings are silent and a charged duck has a dry cue and a spatial arc',()=>{
  const {game,audio,log}=scene();
  game.target.charged=true;
  audio.event('warnDuck',1,game);
  assert.equal(log.length,0);
  audio.event('warnDuck',0,game);
  assert.equal(log[0][0],5);
  assert.equal(log[0][3],0);
  assert.equal(log[0][4],true);
  assert.equal(log[1][0],'arc');
  assert.ok(log[1][3]>0);
});
