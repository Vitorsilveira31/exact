function $locale(tag){
  // The browser knows the grammar. Its result has replaced outdated codes, so the order and the
  // case are set here.
  try{Intl.getCanonicalLocales(tag)}catch{return ''}
  const sorted=(parts,key)=>parts.sort((a,b)=>(a=key(a))<(b=key(b))?-1:+(a>b)),two=s=>s.slice(0,2);
  const language=([first,...rest])=>[first,...rest.sort((a,b)=>kind(a)-kind(b)||(a<b?-1:1))];
  const kind=s=>/^[a-z]{4}$/.test(s)?0:s.length<4?1:2;
  const [open,...own]=tag.toLowerCase().split('-x-'),[name,...extensions]=open.split(/-(?=[a-z\d]-)/);
  const parts=language(name.split('-')).map((s,i)=>!i||kind(s)>1?s:kind(s)?s.toUpperCase():s[0].toUpperCase()+s.slice(1));
  for(const extension of sorted(extensions,s=>s[0])){
    const unicode=extension[0]==='u';
    let [head,...fields]=extension.split(unicode?/-(?=[a-z\d][a-z](?:-|$))/:/^t/.test(extension)?/-(?=[a-z]\d(?:-|$))/:/$^/);
    head=head.split('-');
    if(unicode){
      head=['u',...new Set(head.slice(1).sort())];
      fields=sorted(fields,two).filter((s,i,all)=>!i||two(s)!==two(all[i-1])).map(s=>s.slice(2)==='-true'?two(s):s);
    }else if(extension[0]==='t'){
      if(head[1])head=['t',...language(head.slice(1))];
      sorted(fields,two);
    }
    parts.push(...head,...fields);
  }
  return [parts.join('-'),...own].join('-x-');
}
