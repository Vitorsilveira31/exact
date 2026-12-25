function $localDuration(ms,style,units,l){
  const all=$names[l],[letters,...forms]=all.durations[style];
  return $elapsed(ms,units,(parts,minus)=>{
    const text=parts.map(([n,i])=>$localForm(n,letters,forms[i],l));
    // Hebrew sets its `and` apart with a hyphen only from a digit.
    const join=i=>forms[parts.length===2?3:3+i][0].replace(/-$/,/\d/.test(text[i])?'-':'');
    return (minus?all.numbers.decimal[0][1]:'{#}').replace('{#}',()=>text.reduce((out,part,i)=>out+join(i)+part));
  });
}
