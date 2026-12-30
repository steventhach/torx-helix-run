import { test } from 'node:test';
import assert from 'node:assert/strict';
// No real audio output: ZzFX creates its AudioContext on import.
globalThis.AudioContext = class {};
const { ZZFX, ZZFXSound, zzfx } = await import('zzfx');
test('pinned ZzFX module exports load', () => {
  assert.equal(typeof zzfx, 'function');
  assert.equal(typeof ZZFXSound, 'function');
  assert.equal(ZZFX.sampleRate, 44100);
});
test('deterministic short sound-effect buffer is non-silent and finite', () => {
  const args = [0.5, 0, 440, 0.005, 0.025, 0.04];
  const a = ZZFX.buildSamples(...args);
  const b = ZZFX.buildSamples(...args);
  assert.ok(a instanceof Float32Array);
  assert.ok(a.length > 1000 && a.length < 44100);
  assert.ok(a.every(Number.isFinite));
  assert.ok(a.some(x => Math.abs(x) > 0.01));
  assert.deepEqual(a, b);
});
test('precache class produces samples', () => {
  const s = new ZZFXSound([0.3,0,220,0.01,0.01,0.05]);
  assert.ok(s.samples.length > 0 && s.samples.every(Number.isFinite));
});
