// Mounts one surface on a canvas of the page: opens its worker when the canvas is first on the
// screen, and passes it what the canvas hears.
const NO_GPU='This browser has no WebGPU. Show another view from error=.';
const DOWN=0,MOVE=1,UP=2,CANCEL=3,HOVER=4,LEAVE=5;
const ERROR=0,MESSAGE=1,RECORD=2,DESCRIPTION=3;
const MOST_POSTS=64;
/** How far two fingers move apart or together, in points, before they pinch. */
const SLOP=8;
/** A trackpad's pinch comes as wheel events, which name no end. */
const PINCH_IDLE=150;
const LINE=16,NOTCHES=[100,120];

export function mount(canvas,{row,args,fonts,keyTarget,onRecord,onError}) {
  const listeners=new AbortController(),{signal}=listeners;
  const on=(target,type,heard,options)=>target.addEventListener(type,heard,{...options,signal});
  let worker,records=0,box,visible=false,given='[]',passed;
  const posts=[];
  const send=(name,text,...numbers)=>worker?.postMessage([name,text,...numbers]);

  // The canvas's style holds each colour among the arguments. The browser resolves it for the
  // canvas's place, and a transition tells of a new value.
  const property=i=>`--exact-surface-${i}`;
  const colors=args.flatMap(([,kind],i)=>kind==='color'?[i]:[]);
  for(const i of colors)
    try{CSS.registerProperty({name:property(i),syntax:'<color>',inherits:false,initialValue:'transparent'});}
    catch{} // Another canvas registered it.
  const known=args.map(()=>[0,0,0,0]);
  const rgba=(color,i)=>{
    const [,space,numbers]=/^(color\(srgb|rgba?\() *([-+.\de,/ ]+)\)$/.exec(color)??[];
    if(!numbers)return known[i];
    const [r,g,b,a=1]=numbers.split(/[,/ ]+/).map(Number),unit=space==='color(srgb'?1:255;
    return known[i]=[r/unit,g/unit,b/unit,a].map(n=>Math.round(Math.min(1,Math.max(0,n))*255));
  };
  const pass=()=>{
    const live=JSON.parse(given);
    if(!worker||!args.length||live.length+colors.length<args.length)return;
    const style=colors.length&&getComputedStyle(canvas);
    const text=JSON.stringify(args.map((_,i)=>colors.includes(i)?rgba(style.getPropertyValue(property(i)),i):live.shift()));
    if(text===passed)return;
    passed=text;
    send('args',text);
  };
  if(colors.length)on(canvas,'transitionrun',pass);

  // A ResizeObserver answers a canvas's size in the pixels of the display where the browser knows it.
  const sized=new ResizeObserver(([{devicePixelContentBoxSize:[pixels]=[],contentRect}])=>{
    box=pixels?[pixels.inlineSize,pixels.blockSize]
      :[contentRect.width,contentRect.height].map(n=>Math.round(n*devicePixelRatio));
    send('resize',null,...box,devicePixelRatio);
  });
  try{sized.observe(canvas,{box:'device-pixel-content-box'});}
  catch{sized.observe(canvas);}

  const visibility=()=>send('hide',null,Number(document.hidden||!visible));
  const seen=new IntersectionObserver(entries=>{
    visible=entries.at(-1).isIntersecting;
    if(visible&&!worker)return open();
    // A canvas in a hidden box has no transitions.
    if(visible&&colors.length)pass();
    visibility();
  });
  seen.observe(canvas);

  function open() {
    if(!navigator.gpu){
      seen.disconnect();
      onError(NO_GPU);
      return;
    }
    worker=new Worker(new URL('./worker.mjs',import.meta.url),{type:'module'});
    worker.onmessage=({data:[told,text]})=>{
      if(told===ERROR)onError(text);
      else if(told===MESSAGE)keyTarget.dispatchEvent(new MessageEvent('message',{data:text}));
      else if(told===RECORD)onRecord(JSON.parse(text),++records);
      else if(told===DESCRIPTION)canvas.setAttribute('aria-description',text);
    };
    worker.onerror=event=>onError(event.message||'The surface did not load.');
    const offscreen=canvas.transferControlToOffscreen();
    worker.postMessage({canvas:offscreen,row,args,fonts},[offscreen]);
    if(box)send('resize',null,...box,devicePixelRatio);
    pass();
    if(document.hidden)send('hide',null,1);
    if(!focused)send('focus',null,0);
    for(const text of posts.splice(0))send('message',text);
  }

  let focused=document.hasFocus();
  const focus=now=>{
    if(now===focused)return;
    focused=now;
    send('focus',null,Number(now));
  };
  on(window,'focus',()=>focus(true));
  on(window,'blur',()=>{held.clear();focus(false);});
  on(document,'visibilitychange',visibility);

  /** Points from the canvas's corner, also where a transform scales it. */
  const at=({clientX,clientY})=>{
    const rect=canvas.getBoundingClientRect();
    return [(clientX-rect.left)*canvas.clientWidth/rect.width,(clientY-rect.top)*canvas.clientHeight/rect.height];
  };
  const modifiers=event=>event.shiftKey|event.ctrlKey<<1|event.altKey<<2|event.metaKey<<3;
  const contacts=new Map();
  const point=(phase,event,contact,button)=>
    send('pointer',null,phase,contact,button,modifiers(event),...at(event));

  // Two fingers that pinch end their contacts, and count for nothing more until they lift.
  let pinch;
  const spread=()=>{
    const [[ax,ay],[bx,by]]=[...contacts.values()].map(contact=>contact.at);
    return {at:[(ax+bx)/2,(ay+by)/2],apart:Math.max(1,Math.hypot(ax-bx,ay-by))};
  };
  const pinches=()=>contacts.size===2&&[...contacts.values()].every(contact=>contact.touch);

  on(canvas,'pointerdown',event=>{
    if(contacts.has(event.pointerId)||pinch?.on)return;
    focus(true);
    canvas.focus({preventScroll:true});
    canvas.setPointerCapture(event.pointerId);
    const used=[...contacts.values()].map(contact=>contact.slot);
    let slot=0;
    while(used.includes(slot))slot++;
    contacts.set(event.pointerId,{slot,button:event.button,touch:event.pointerType==='touch',at:at(event)});
    pinch=pinches()?spread():undefined;
    point(DOWN,event,slot,event.button);
  });
  on(canvas,'pointermove',event=>{
    const contact=contacts.get(event.pointerId);
    if(!contact){
      if(event.pointerType!=='touch'&&!event.buttons)point(HOVER,event,0,0);
      return;
    }
    contact.at=at(event);
    if(pinch?.on&&contacts.size<2)return;
    if(pinch){
      const now=spread();
      if(!pinch.on){
        if(Math.abs(now.apart-pinch.apart)>SLOP){
          for(const {slot,button,at} of contacts.values())send('pointer',null,CANCEL,slot,button,0,...at);
          send('pinch',null,DOWN,...now.at,1);
          pinch={...now,on:true};
          return;
        }
      }else{
        send('pinch',null,MOVE,...now.at,now.apart/pinch.apart);
        pinch={...now,on:true};
        return;
      }
    }
    const steps=event.getCoalescedEvents?.()??[];
    for(const step of steps.length?steps:[event])point(MOVE,step,contact.slot,contact.button);
  });
  const lift=phase=>event=>{
    const contact=contacts.get(event.pointerId);
    if(!contact)return;
    if(pinch?.on){
      if(contacts.size===2)send('pinch',null,phase,...pinch.at,1);
      contacts.delete(event.pointerId);
      if(!contacts.size)pinch=undefined;
      return;
    }
    contacts.delete(event.pointerId);
    pinch=undefined;
    point(phase,event,contact.slot,contact.button);
  };
  on(canvas,'pointerup',lift(UP));
  on(canvas,'pointercancel',lift(CANCEL));
  on(canvas,'lostpointercapture',lift(CANCEL));
  on(canvas,'pointerleave',event=>{
    if(event.pointerType!=='touch'&&!contacts.has(event.pointerId))point(LEAVE,event,0,0);
  });
  on(canvas,'contextmenu',event=>event.preventDefault());

  /** Whether `touch-action` leaves a scroll in this direction to the page. */
  const leaves=(right,down)=>{
    const action=getComputedStyle(canvas).touchAction;
    return action==='auto'||action==='manipulation'||action.includes(Math.abs(right)>Math.abs(down)?'pan-x':'pan-y');
  };
  let squeeze;
  const release=()=>{
    if(squeeze)send('pinch',null,UP,...squeeze.at,1);
    clearTimeout(squeeze?.timer);
    squeeze=undefined;
  };
  on(canvas,'wheel',event=>{
    // Firefox counts a wheel's steps in lines only if the mode is read before the distance.
    const mode=event.deltaMode,pixels=mode===WheelEvent.DOM_DELTA_PIXEL;
    const unit=pixels?1:mode===WheelEvent.DOM_DELTA_LINE?LINE:canvas.clientHeight;
    const right=event.deltaX*unit,down=event.deltaY*unit;
    if(event.ctrlKey){
      event.preventDefault();
      const scale=Math.exp(-down/100);
      if(!squeeze)send('pinch',null,DOWN,...at(event),1);
      clearTimeout(squeeze?.timer);
      squeeze={at:at(event),timer:setTimeout(release,PINCH_IDLE)};
      send('pinch',null,MOVE,...squeeze.at,scale);
      return;
    }
    if(leaves(right,down))return;
    event.preventDefault();
    // No event says what device it is from. A wheel with steps turns by lines, or by 100 or 120
    // pixels a notch. Two cases cannot be told: a trackpad that moves by just that much counts as a
    // wheel, and a wheel whose notch is another size, as on a Mac or a zoomed page, as a trackpad.
    const steps=!pixels||NOTCHES.some(notch=>(down||right)%notch===0);
    send('wheel',null,Number(!steps),...at(event),right,down);
  },{passive:false});

  const held=new Set();
  const releaseKeys=()=>{
    for(const code of held)send('key',code,0);
    held.clear();
  };
  on(keyTarget,'keydown',event=>{
    if(event.defaultPrevented||event.target!==canvas&&event.target!==keyTarget||!event.code)return;
    held.add(event.code);
    send('key',event.code,1);
    // The browser keeps its shortcuts, and Tab leaves the canvas.
    if(!event.ctrlKey&&!event.metaKey&&!event.altKey&&!/^(Tab|Escape|F\d+)$/.test(event.code))event.preventDefault();
  });
  on(keyTarget,'keyup',event=>{
    if(held.delete(event.code))send('key',event.code,0);
    // A Mac tells of no other key that rises while Command is down.
    if(event.key==='Meta')releaseKeys();
  });
  on(keyTarget,'focusout',releaseKeys);

  return {
    ready:Promise.resolve(true),
    values(text){
      given=text;
      pass();
    },
    post(text){
      if(worker)send('message',text);
      else if(posts.length<MOST_POSTS)posts.push(text);
    },
    close(){
      listeners.abort();
      sized.disconnect();
      seen.disconnect();
      clearTimeout(squeeze?.timer);
      worker?.terminate();
      worker=undefined;
    },
  };
}
