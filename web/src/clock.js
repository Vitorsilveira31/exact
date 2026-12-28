const c=globalThis.exactClock||{now:()=>performance.now(),set:setTimeout.bind(),clear:clearTimeout.bind()};
let h,s;
function tick(K){const n=c.now();K?.forEach((k,i)=>{const t=T[i];if(k!==t.k){t.k=k;t.at=k===null?Infinity:t.at>n||t.d?n+t.d:t.at;}});const t=T.reduce((a,b)=>a.at>b.at?b:a);if(t.at===s)return;c.clear(h);if(t.at<1/0)h=c.set(()=>{s=-1;if(hidden||!r.isConnected)return;if(c.now()>=t.at){t.at=Infinity;turn(t.f);}tick();},Math.min(2**31-1,Math.ceil(t.at-n)));s=t.at;}
