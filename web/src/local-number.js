function $localNumber(n,style,detail,l){
  if(!Number.isFinite(n))return '';
  const all=$names[l],[signs,least,most,[point,comma,sizes],compact,plurals]=all.numbers[style+detail];
  const precision=compact?{maximumSignificantDigits:17}:{minimumFractionDigits:least,maximumFractionDigits:most};
  let form='{#}',[int,frac='']=Intl.NumberFormat('en-US',{style:style==='percent'?style:'decimal',useGrouping:false,...precision})
    .format(Math.abs(n)).replace('%','').split('.');
  if(compact){
    const len=int==='0'?0:int.length,at=Math.min(len,compact.length)-1,[shown,other,words]=compact[at]??[];
    const digits=(len?int:'')+frac,cut=shown?len-Math.max(0,at+1-shown):len;
    int=digits.slice(0,cut);frac=digits.slice(cut);
    frac=frac.slice(0,int?int.length>1?0:1:(/[1-9]/.exec(frac)?.index??frac.length)+2).replace(/0+$/,'');
    int||='0';
    const last=+int.slice(-3);
    if(shown)form=words?.[frac?plurals[1][int.slice(-1)*10+ +frac[0]-10]:plurals[0][last<200&&int.length<4?last:100+last%100]]??other;
  }
  const size=i=>+(sizes[i]??3),grouped=int.length>=size(0)+Math.max(compact?2:1,size(2)),own=d=>all.digits?.[d]??d;
  const text=[...int].map((d,i)=>{
    const over=int.length-i-size(0);
    return (i&&grouped&&over>=0&&over%size(1)===0?comma:'')+own(d);
  }).join('')+(frac&&point+[...frac].map(own).join(''));
  const minus=n<0||!compact&&Object.is(n,-0);
  return signs[+minus].replace('{#}',()=>form.replace('{#}',()=>text));
}
