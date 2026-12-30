// Fullscreen must be requested synchronously from the user's Play/Resume gesture.
export function displayController(doc = document, win = window) {
  const root = doc.documentElement;
  const installed = () => win.navigator.standalone === true ||
    ['standalone', 'fullscreen'].some(mode => win.matchMedia('(display-mode: '+mode+')').matches);
  const active = () => Boolean(doc.fullscreenElement || doc.webkitFullscreenElement);
  const supported = () => Boolean((root.requestFullscreen && doc.fullscreenEnabled !== false) ||
    (root.webkitRequestFullscreen && doc.webkitFullscreenEnabled !== false));
  async function enter() {
    if (active() || installed()) return true;
    if (!supported()) return false;
    try {
      if (root.requestFullscreen && doc.fullscreenEnabled !== false)
        await root.requestFullscreen({navigationUI: 'hide'});
      else await root.webkitRequestFullscreen();
      return true;
    } catch { return false; }
  }
  async function exit() {
    if (!active()) return;
    try { await (doc.exitFullscreen || doc.webkitExitFullscreen).call(doc); }
    catch { /* Browser owns the final state. */ }
  }
  return {installed, active, supported, enter, exit};
}
export async function immersive(doc = document, orientation = screen.orientation, win = window) {
  if (!await displayController(doc,win).enter()) return;
  try { await orientation?.lock?.('landscape'); } catch { /* rotation stays manual */ }
}
export function drawingScale(width, height, dpr, mobile) {
  const budget = mobile ? 1350000 : 3500000;
  return Math.min(dpr, mobile ? 1.65 : 2, Math.sqrt(budget / (width * height)));
}

export function fitScreen(renderer, camera, mobile) {
  const viewport = window.visualViewport;
  const game = document.getElementById('game');
  let pending = true;
  let width=0, height=0, ratio=0;
  let resolutionScale = 1;
  function resize() {
    pending = false;
    const w = game.clientWidth;
    const h = game.clientHeight;
    if (!w || !h) return;
    const scale=drawingScale(w,h,devicePixelRatio,mobile)*resolutionScale;
    if(w===width && h===height && scale===ratio)return false;
    width=w; height=h; ratio=scale;
    renderer.setDrawingBufferSize(w,h,scale);
    camera.aspect = w / h;
    camera.fov = camera.aspect < 1 ? 65 : 49;
    camera.updateProjectionMatrix();
    return true;
  }
  function schedule() { pending=true; }
  for (const event of ['resize','orientationchange','pageshow']) window.addEventListener(event,schedule);
  for (const event of ['fullscreenchange','webkitfullscreenchange']) document.addEventListener(event,schedule);
  new ResizeObserver(schedule).observe(game);
  viewport?.addEventListener('resize',schedule);
  screen.orientation?.addEventListener('change',schedule);
  // Resizing clears WebGL's drawing buffer. Only do it at the beginning
  // of a game frame, before rendering, even while paused or on results.
  return scale=>{
    if(!pending && scale===resolutionScale)return false;
    resolutionScale=scale;
    return resize();
  };
}
