let $left=65536,$deep=0;
const $charged=new Map();
const $step=n=>{
  const left=$left-n;
  $left=$deep?left:65536;
  if(left<0)throw Error('IterationLimit: one evaluation took more than 65,536 list steps. iOS, macOS, Android, Linux and Windows refuse it at the same limit. A published web page does not, and only gets slow. `exact check` names the lists.');
};
const $each=(items,filter,fn)=>{
  $deep++;
  const step=(item,i)=>{$step(1);return fn(item,i)};
  try{return filter?items.filter(step):items.map(step)}
  finally{if(!--$deep)$left=65536}
};
const $derive=(key,charged,read)=>{
  const outer=$left;
  const run=body=>{$left=65536;const value=body();$charged.set(key,65536-$left);return value};
  $deep++;
  try{return read(run)}
  finally{$deep--;$left=outer;if(charged&&$deep)$step($charged.get(key)||0)}
};
