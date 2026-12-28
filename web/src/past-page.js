{const tab='exact:tab:/*app.key*/',key='exact:af:/*app.key*/';
const read=(store,name)=>{try{return globalThis[store].getItem(name);}catch{}};
const raw=read('localStorage',key)||read('sessionStorage',key);
const gen=(globalThis.navigation?.currentEntry?.getState()??history.state)?.authGen??read('sessionStorage',tab);
let mark=raw===undefined?-1:0;
try{mark=Number(JSON.parse(raw)?.g??raw)||0;}catch{}
const old=gen&&gen!=mark;
try{sessionStorage[old?'removeItem':'setItem'](tab,mark);}catch{}
if(old){
document.write('<plaintext hidden>');
addEventListener('pageshow',()=>setTimeout(()=>location.replace(location.href.split('#')[0])));
}}
