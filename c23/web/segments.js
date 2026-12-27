// Share the upstream media-query and viewport rectangle watchers. A
// rotation can change both axes before their individual events arrive.
export function segmentedViewport(ex,changed) {
  const density=WATCH_DENSITY && watchViewportResolution(changed);
  let paused=false;
  if (WATCH_DENSITY) {
    window.addEventListener('pagehide',()=>{
      paused=true;
      density.close();
    });
    window.addEventListener('pageshow',()=>{
      if (!paused) return;
      paused=false;
      density.refresh();
      changed();
    });
  }
  const posture=WATCH_POSTURE && watchViewportPosture(changed);
  const horizontal=WATCH_SEGMENTS && watchViewportSegments('horizontal',changed);
  const vertical=WATCH_SEGMENTS && watchViewportSegments('vertical',changed);
  return (width,height,reduced,pointer,transparency)=>{
    if (paused) return 0;
    if (WATCH_POSTURE) posture.refresh();
    if (WATCH_SEGMENTS) {
      horizontal.refresh();
      vertical.refresh();
    }
    const mode=WATCH_POSTURE ? posture.read() : 'continuous';
    if (mode!=='continuous' && mode!=='folded') return 0;
    return ex.ex_segments(width,height,reduced,pointer,transparency,+(mode==='folded'),
      WATCH_SEGMENTS ? horizontal.read() : 1, WATCH_SEGMENTS ? vertical.read() : 1,
      WATCH_DENSITY ? density.read() : 1);
  };
}
