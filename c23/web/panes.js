// Both examples use their original, bundled localhost pages. Browser navigation
// stays inside the bundle. No proxy or live server is used by these views.
const origin='http://127.0.0.1:8080';
const localStyle="default-src 'none'; style-src 'unsafe-inline'; form-action 'none'; base-uri 'none'";
function policy(scripts) {
  return '<meta http-equiv="Content-Security-Policy" content="'+localStyle+
    (scripts?"; script-src 'unsafe-inline'":'')+'">';
}
function frame(parent,title,scripts=false) {
  const view=document.createElement('iframe');
  view.title=title;
  view.style.cssText='display:block;width:100%;height:100%;border:0;min-height:0';
  view.setAttribute('sandbox',scripts?'allow-scripts':'allow-same-origin');
  parent.append(view);
  return view;
}

// Runs in the form's sandbox, which has no same-origin access to its parent.
// Only a transferred MessagePort can issue commands. Form notices must come
// from the form window, with the same size and rate caps as the macOS module.
function bridge() {
  const size=s=>new TextEncoder().encode(s).length;
  addEventListener('message',function connect(e) {
    if (e.source!==parent || !e.isTrusted || !e.ports[0]) return;
    removeEventListener('message',connect);
    const port=e.ports[0], recent=[];
    addEventListener('message',e=>{
      if (e.source!==window || !e.isTrusted || typeof e.data!=='string' || size(e.data)>512) return;
      const now=performance.now();
      if (recent.length===8) {
        if (now-recent[0]<1000) return;
        recent.shift();
      }
      recent.push(now);
      port.postMessage({notice:e.data});
    });
    port.onmessage=({data})=>{
      const {kind,selector,text}=data;
      const target=selector[0]==='#' && size(selector)<=128 && document.getElementById(selector.slice(1));
      let reply='Unsupported target';
      if (kind==='type' && target instanceof HTMLInputElement && target.type==='text' &&
          target.matches(':enabled') && !target.readOnly && target.autocomplete==='off' && size(text)<=512) {
        target.value=text;
        target.dispatchEvent(new Event('input',{bubbles:true}));
        reply='Typed';
      } else if (kind==='click' && target instanceof HTMLButtonElement &&
                 target.type==='button' && target.matches(':enabled')) {
        target.click();
        reply='Clicked';
      } else if (kind==='read' && target instanceof HTMLElement && target.getClientRects().length)
        reply=target.innerText.slice(0,4096);
      port.postMessage({reply});
    };
  });
}

function plantForm(el,html,emit) {
  const view=frame(el,emit?'Form':'Reference',true);
  const {port1,port2}=new MessageChannel();
  if (emit) {
    port1.onmessage=({data})=>{
      if (typeof data.reply==='string') emit(data.reply);
      if (typeof data.notice==='string') emit(data.notice,true);
    };
    view.addEventListener('load',()=>view.contentWindow.postMessage('connect','*',[port2]),{once:true});
  }
  // A sandboxed srcdoc has an opaque origin; "/" means the current origin
  // for postMessage. The page still posts its notice solely to itself.
  view.srcdoc=html.replace('<meta charset="utf-8">',policy(true))
    .replace('window.location.origin','"/"')+(emit?'<script>('+bridge.toString()+')()<\/script>':'');
  return (kind,args)=>port1.postMessage({kind,...args});
}

function readingDesk(el,home,load,emit) {
  const stack=[],bar=document.createElement('div'),body=document.createElement('div');
  el.style.cssText='display:flex;flex-direction:column;min-width:0;position:relative';
  bar.style.cssText='flex:none;padding:5px;display:grid;gap:4px;background:ButtonFace;color:ButtonText;font-size:12px;min-width:0';
  body.style.cssText='flex:1;min-height:0;position:relative';
  el.append(bar,body);
  const tabs=document.createElement('div'),tools=document.createElement('div'),location=document.createElement('span');
  tabs.style.cssText=tools.style.cssText='display:flex;gap:3px;min-width:0;align-items:center';
  bar.append(tabs,tools);
  let selected, floating=false, hidden=false, inspect=false, snapshot;
  function button(title,label,press) {
    const b=document.createElement('button');
    b.textContent=label;
    b.setAttribute('aria-label',title);
    b.title=title;
    b.onclick=press;
    return b;
  }
  const add=button('New tab','+',()=>open(home));
  const close=button('Close tab','×',()=>{
    if (stack.length<=1) return;
    const index=stack.indexOf(selected);
    selected.view.remove();
    stack.splice(index,1);
    select(stack[Math.min(index,stack.length-1)]);
  });
  const back=button('Back','‹',()=>navigate(-1)), forward=button('Forward','›',()=>navigate(1));
  const reload=button('Reload','↻',()=>navigate(0));
  location.style.cssText='flex:1;font:12px system-ui;white-space:nowrap;overflow:hidden;text-overflow:ellipsis';
  const find=document.createElement('input');
  find.type='search'; find.placeholder='Find';
  find.setAttribute('aria-label','Find');
  find.style.cssText='width:28%;min-width:44px';
  find.onkeydown=e=>{
    if (e.key!=='Enter' || !find.value) return;
    const win=selected.view.contentWindow;
    emit(win.find(find.value,false,false,true)?'Match found':'No match');
  };
  tools.append(back,forward,reload,location,find);
  function live() {
    snapshot?.remove(); snapshot=null;
    if (selected) selected.view.style.visibility='';
  }
  function select(tab) {
    live();
    selected=tab;
    tabs.replaceChildren();
    for (const item of stack) {
      item.view.style.display=item===selected?'block':'none';
      const b=button(item.title,item.title,()=>select(item));
      b.style.cssText='flex:1;overflow:hidden;text-overflow:ellipsis;min-width:0;white-space:nowrap';
      b.setAttribute('aria-pressed',String(item===selected));
      tabs.append(b);
    }
    tabs.append(add,close);
    add.disabled=stack.length>=4;
    close.disabled=stack.length<=1;
    back.disabled=!tab.cursor;
    forward.disabled=tab.cursor===tab.pages.length-1;
    location.textContent=origin+tab.pages[tab.cursor];
    emit(tab.title);
  }
  function navigate(delta) {
    const tab=selected;
    if (!tab.pages[tab.cursor+delta]) return;
    tab.cursor+=delta;
    const path=tab.pages[tab.cursor];
    const view=tab.view;
    view.onload=()=>{
      const doc=view.contentDocument;
      if (!doc?.title) return;
      tab.title=doc.title;
      view.title=tab.title;
      doc.body.style.zoom=tab.zoom;
      for (const link of doc.links) {
        const next=link.getAttribute('data-route');
        link.addEventListener('click',e=>{
          e.preventDefault();
          if (!['/article.html','/shore.html'].includes(next)) return;
          if (link.target==='_blank') open(next);
          else {
            tab.pages.splice(tab.cursor+1,Infinity,next);
            navigate(1);
          }
        });
      }
      doc.addEventListener('mouseover',e=>{
        if (inspect && selected===tab)
          location.textContent=e.target.localName+' · '+e.target.clientWidth+' × '+e.target.clientHeight;
      });
      doc.addEventListener('keydown',e=>{
        if (!(e.metaKey||e.ctrlKey) || !['+','=','-','0'].includes(e.key)) return;
        e.preventDefault();
        tab.zoom=e.key==='0'?1:Math.max(.25,Math.min(5,tab.zoom+(e.key==='-'?-.25:.25)));
        doc.body.style.zoom=tab.zoom;
      });
      if (selected===tab) select(tab);
    };
    view.srcdoc=load(path);
  }
  function open(path) {
    if (stack.length===4) return emit('Close a tab before opening another article');
    live();
    const view=frame(body,'Article');
    selected={view,pages:[path],cursor:0,zoom:1,title:'Article'};
    stack.push(selected);
    select(selected);
    navigate(0);
  }
  function capture() {
    if (snapshot) { live(); return emit('Live article'); }
    const view=selected.view, doc=view.contentDocument;
    if (!doc?.body || !view.clientWidth || !view.clientHeight) return emit('Snapshot unavailable');
    // Freeze a copy of this local, scriptless document at its current size
    // and scroll offset without requesting a screen capture.
    const root=doc.documentElement.cloneNode(true);
    root.querySelectorAll('meta').forEach(meta=>meta.remove());
    const w=view.clientWidth,h=view.clientHeight;
    const fragment=new XMLSerializer().serializeToString(root);
    const svg='<svg xmlns="http://www.w3.org/2000/svg" width="'+w+'" height="'+h+'">'+
      '<foreignObject y="-'+view.contentWindow.scrollY+'" width="'+w+'" height="'+doc.documentElement.scrollHeight+'">'+fragment+'</foreignObject></svg>';
    const image=new Image();
    image.alt='Article snapshot';
    image.style.cssText='position:absolute;inset:0;width:100%;height:100%;object-fit:contain';
    image.onload=()=>{ if(snapshot===image) emit('Snapshot. Compare again to return to the live article.'); };
    image.onerror=()=>{ if(snapshot===image) { live(); emit('Snapshot unavailable'); } };
    image.src='data:image/svg+xml;charset=utf-8,'+encodeURIComponent(svg);
    snapshot=image;
    view.style.visibility='hidden';
    body.append(image);
  }
  open(home);
  return kind=>{
    if (kind==='focus') selected.view.focus();
    if (kind==='capture') capture();
    if (kind==='toggle') {
      hidden=!hidden; body.hidden=hidden;
      emit(hidden?'Article hidden':'Article visible');
    }
    if (kind==='inspect') {
      inspect=!inspect;
      if (!inspect) location.textContent=origin+selected.pages[selected.cursor];
      emit(inspect?'Web Inspector enabled':'Web Inspector disabled');
    }
    if (kind==='float') {
      floating=!floating;
      Object.assign(el.style,floating?{
        position:'fixed',right:'4vw',bottom:'5vh',zIndex:'1',boxShadow:'0 8px 36px #0005',
        resize:'both',overflow:'hidden',background:'Canvas',maxHeight:'85vh',
      }:{
        position:'relative',right:'',bottom:'',zIndex:'',boxShadow:'',resize:'',overflow:'',background:'',
        width:'63%',height:'460px',maxHeight:'',
      });
      emit(floating?'Article floating':'Article docked');
    }
  };
}

export function panes(ex,read,write,refresh) {
  const targets=new Map();
  const source=path=>read(ex.ex_page_html(write(path)));
  function article(path) {
    return source(path)
      .replace('<meta charset="utf-8">',policy(false))
      .replace('<link rel="stylesheet" href="notes.css">','<style>'+source('/notes.css')+'</style>')
      .replace(/href="(article|shore)\.html"/g,'href="#" data-route="/$1.html"');
  }
  function attach(i,el,tag,attrs) {
    if (!['reference-page','check-page','article-pane'].includes(tag)) return;
    const url=new URL(attrs['data-source']);
    if (url.origin!==origin || !['/','/reference.html','/article.html'].includes(url.pathname)) return;
    const emit=(value,notice=false)=>queueMicrotask(()=>{
      const ptr=write(value);
      if (ptr && ex.ex_event(i,notice?131072:65536,ptr)) refresh();
    });
    if (tag==='check-page') targets.set(attrs.id,plantForm(el,source('/'),emit));
    else if (tag==='article-pane') targets.set(attrs.id,readingDesk(el,url.pathname,article,emit));
    else if (url.pathname==='/') plantForm(el,source('/'));
    else frame(el,'Reference').srcdoc=article(url.pathname);
  }
  function commands() {
    for (;;) {
      const kind=read(ex.ex_effect_kind());
      if (!kind) break;
      const args=JSON.parse(read(ex.ex_effect_args()));
      ex.ex_effect_pop();
      targets.get(args.target)?.(kind,args);
    }
  }
  return {attach,commands};
}
