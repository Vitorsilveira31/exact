let $held=[];
const $peers={/*peers*/};
/*fixed{*/// The arguments of a row that never change, which it does not keep.
const $fixed={/*fixed-args*/};
/*}else{*//*}fixed*/function $answerKey(row,index){return JSON.stringify(/*keyed{*/row.signature??/*}else{*//*}keyed*//*esm{*/row.lastKey??/*}else{*//*}esm*/row.identity/*fixed{*/??$fixed[index]?.()/*}else{*//*}fixed*/);}
// `answer` names the arguments that the value of a row answers. A turn starts by saving its rows.
function $hold(){
  for(const [index,row]of resources.entries())
    if(!row.enabled)row.answer=null;
    else if(!row.pending&&!row.failed/*stream{*/&&!row.empty/*}else{*//*}stream*//*drops{*/&&row.dropped!==row.value/*}else{*//*}drops*/)row.answer=$answerKey(row,index);
  return resources;
}
/*drops{*/// The login can have changed. No row takes an answer that arrived before this turn, nor a later
// text, number or boolean equal to it.
function $dropAnswers(){
  $held=[];
  for(const row of resources){row.dropped=row.value;row.answer=null;}
}
/*}else{*//*}drops*/
// A row that asked in this turn starts from the answer that a peer held before this turn.
function $takeAnswers(){
  let took=false;
  for(const [index,row]of resources.entries()){
    const peers=$peers[/*keyed{*/row.family??/*}else{*//*}keyed*/index],was=$held[index];
    if(!peers/*keyed{*/||row.members/*}else{*//*}keyed*/||!row.enabled||!row.pending)continue;
    const key=$answerKey(row,index);
    // The same request is still on its way.
    if(row.answer===key||was?.enabled/*keyed{*/&&was.key===row.key/*}else{*//*}keyed*/&&$answerKey(was,index)===key&&was.active===row.active/*esm{*/&&was.seq===row.seq/*}else{*//*}esm*/)continue;
    const held=peers/*keyed{*/.flatMap(i=>$held[i]?.members||[i])/*}else{*//*}keyed*/.map(i=>$held[i])
      .find(r=>r?.enabled&&!r.failed&&r.answer===key);
    if(held){row.value=held.value;row.answer=key;took=true;}
  }
  return took;
}
// Later questions can read a taken answer. A second pass keeps the module calls of the first.
function $shareAnswers(){
  while($takeAnswers()){
    /*current{*/$settled();/*}else{*//*}current*/
    /*esm{*/const jobs=$appPending;/*}else{*//*}esm*/
    /*gates*/
    /*esm{*/$appPending=[...jobs,...$appPending];/*}else{*//*}esm*/
  }
}
