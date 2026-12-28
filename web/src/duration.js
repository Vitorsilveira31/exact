// The parts of a length that are shown, each a count and the place of its unit, and whether it is negative.
function $elapsed(ms,units,write){
  if(!Number.isFinite(ms))return '';
  const seconds=Math.floor(Math.floor(Math.abs(ms))/1e3),last=units==='hours-minutes-seconds'?2:1;
  const hours=units==='minutes'?0:Math.floor(seconds/3600);
  const counts=[hours,Math.floor((seconds-hours*3600)/60),seconds-Math.floor(seconds/60)*60];
  const shown=[0,1,2].filter(i=>i<=last&&counts[i]>0);
  if(!shown.length)shown.push(seconds>0?2:last);
  return write(shown.map(i=>[counts[i],i]),ms<0&&seconds>0);
}
