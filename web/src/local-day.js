function $localDay(then,now,offset,mode,l){
  const w=$wall(then,offset),n=$wall(now,offset);if(w!==w||n!==n)return '';
  const all=$names[l],f=all.day,at=new Date(w),apart=Math.floor(w/864e5)-Math.floor(n/864e5);
  const date=([form,...names])=>$fill(all,form,names,w),time=()=>$localTime(then,offset,'short',l);
  const near=Math.abs(apart)<2?f.days[(3-apart)%3]:undefined;
  if(mode==='section')return near??(Math.abs(apart)<7?f.labels[at.getUTCDay()]:
    date(at.getUTCFullYear()===new Date(n).getUTCFullYear()?f.thisYear:f.year));
  if(mode==='list')return apart?apart===-1?near:apart<0&&apart>-7?f.weekdays[at.getUTCDay()]:date(f.short):time();
  const day=near??date(f.medium);
  return mode==='day'?day:f.both.replace(/{([DT])}/g,(_,part)=>part==='D'?day:time());
}
