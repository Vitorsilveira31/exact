// The rounded count that is shown, the place and name of its unit, and whether it is past. See `units::relative`.
function $relative(ms,unit,write){
  if(!Number.isFinite(ms))return '';
  const units=[['seconds',1e3,60],['minutes',6e4,60],['hours',36e5,24],['days',864e5,30],['months',2629746e3,12],['years',31556952e3,1/0]];
  const count=([,size])=>Math.round(Math.abs(ms)/size);
  const row=units.find(row=>row[0]===unit&&count(row))??units.find(row=>count(row)<row[2]);
  return write(count(row),units.indexOf(row),row[0],ms<0);
}
