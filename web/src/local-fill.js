function $fill(all,form,names,wall,periods){
  const at=new Date(wall),y=at.getUTCFullYear(),M=at.getUTCMonth()+1,H=at.getUTCHours(),m=at.getUTCMinutes();
  const parts={y,M,d:at.getUTCDate(),H,h:H%12||12,K:H%12,k:H||24,m};
  return form.replace(/{(\w+)}/g,(_,part)=>part==='N'?names[M-1]:part==='R'?all.R[M-1]:part==='E'?names[12+at.getUTCDay()]:
    part==='a'?periods.reduce((name,[from,next])=>from<=H*60+m?next:name,''):
    String(part==='yy'?y%100:parts[part[0]]).padStart(part.length,'0').replace(/\d/g,c=>all.digits?.[c]??c));
}
