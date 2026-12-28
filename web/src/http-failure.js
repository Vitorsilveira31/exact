function httpFailure(body,message/*refusal{*/,source/*}else{*//*}refusal*/){
  let data;
  try{data=JSON.parse(body)}catch{}
  /*refusal{*/const field=refusalFields[source];
  const object=data&&typeof data==='object'&&!Array.isArray(data);
  const read=k=>object&&Object.hasOwn(data,k)&&typeof data[k]==='string'?data[k]:'';
  /*refusal-path{*/const at=path=>{try{const value=$pointer(data,path);return typeof value==='string'?value:''}catch{return ''}};
  /*}else{*//*}refusal-path*/const reason=read('reason')||(field?/*refusal-path{*/field[0]==='/'?at(field):/*}else{*//*}refusal-path*/read(field):'');
  /*}else{*/const reason=data&&Object.hasOwn(data,'reason')&&typeof data.reason==='string'?data.reason:'';
  /*}refusal*/return [reason||'error',message,reason];
}
