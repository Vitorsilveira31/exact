function $timestampAt(day,time,zone,offset=$utcOffsetAt){
  const parts=/^(\d\d):(\d\d)$/.exec(time);
  if(!parts||parts[1]>23||parts[2]>59||!/^\d{4}-\d\d-\d\d$/.test(day)||day<'0001')return null;
  const wall=Date.parse(day)+parts[1]*36e5+parts[2]*6e4;
  if(new Date(wall).toJSON()?.slice(0,10)!==day)return null;
  const shift=ms=>Math.round((offset(ms,zone)??NaN)*6e4);
  const [first,second]=[wall-864e5,wall+864e5].map(near=>{const at=wall-shift(near);return shift(at)===wall-at?at:null});
  return first===second||second===null?first:first===null?second:null;
}
