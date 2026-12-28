// Prints the rounded count with the place of its unit: 999,999 bytes are 1 MB.
function $bytes(n,print){
  if(!Number.isFinite(n))return '';
  for(const [i,size,digits] of [[0,1,0],[1,1e3,0],[2,1e6,1],[3,1e9,2],[4,1e12,2],[5,1e15,2]]){
    if(i<5&&Math.abs(n)>=size*1e3)continue;
    const x=+Intl.NumberFormat('en-US',{useGrouping:false,maximumFractionDigits:digits}).format(n/size);
    if(i===5||Math.abs(x)<1e3)return print(x||0,i);
  }
}
