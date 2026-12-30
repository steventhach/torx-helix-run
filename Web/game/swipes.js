export function bindSwipes(canvas,canAct,act,height){
  let start=null;
  canvas.addEventListener('pointerdown',e=>{
    if(!canAct()||e.isPrimary===false)return;
    start={id:e.pointerId,x:e.clientX,y:e.clientY};
    canvas.setPointerCapture?.(e.pointerId);
  });
  function move(e){
    if(!start||e.pointerId!==start.id)return;
    const dy=e.clientY-start.y,dx=e.clientX-start.x;
    if(Math.abs(dy)>Math.max(24,height()*.055)&&Math.abs(dy)>Math.abs(dx)*.65){
      start=null;
      if(canAct())act(dy<0?'jump':'duck');
    }
  }
  canvas.addEventListener('pointermove',move);
  canvas.addEventListener('pointerup',e=>{move(e);if(e.pointerId===start?.id)start=null});
  for(const type of ['pointercancel','lostpointercapture'])canvas.addEventListener(type,e=>{
    if(e.pointerId===start?.id)start=null;
  });
  return ()=>{start=null};
}
