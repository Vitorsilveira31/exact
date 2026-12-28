// The build-time Wasm module evaluates the route, data, match expressions
// and bindings. Data pages need no script, live routes share their client.
import { lstatSync, mkdirSync, renameSync, writeFileSync } from 'node:fs';
import { binding, describe } from './props.js';
import { headReader, metadataTags } from './head.js';

function markdown(text, escape) {
  function inline(line) {
    const runs = [];
    const span = (s,css='') => '<span'+(css?' style="'+css+'"':'')+'>'+escape(s)+'</span>';
    let from=0;
    for (const m of line.matchAll(/(\*\*|\x60|\*)(.+?)\1/g)) {
      if (from<m.index) runs.push(span(line.slice(from,m.index)));
      const style = m[1]==='**' ? 'font-weight:700;' : m[1]==='*' ? 'font-style:italic;' :
        'font-size:0.92em;font-family:ui-monospace,monospace;';
      runs.push(span(m[2],style));
      from=m.index+m[0].length;
    }
    if (from<line.length) runs.push(span(line.slice(from)));
    return runs.join('');
  }
  return text.split('\n').map((s,i,all) => {
    const heading = /^(#{1,3}) (.+)$/.exec(s);
    if (heading) {
      const n=heading[1].length, size=[0,1.7,1.4,1.2][n];
      return '<h'+n+' style="margin:0;font:inherit"><span style="font-size:'+size+
        'em;font-weight:700;">'+escape(heading[2])+'</span></h'+n+'>';
    }
    if (!s) return '<span style="font-size:0.5em;"><br></span>';
    return inline(s)+(all[i+1]?'<br>':'');
  }).join('');
}

function atomicWrite(file,contents) {
  const tmp=file+'.new-'+process.pid;
  writeFileSync(tmp,contents,{flag:'wx'});
  renameSync(tmp,file);
}

export function publish(ex, indices, escape, language, defaultTitle, documentHtml, snapshots) {
  const {read,write}=binding(ex);
  const documents = new Map(), routes=[];
  const files=new Map();
  const readHead=headReader(ex,read,defaultTitle);
  const page=ex.ex_build_page || ex.ex_live_page;
  for (let j=0; ; j++) {
    const url=snapshots ? snapshots.urls[j] : read(page(j));
    if (!url) break;
    if (!snapshots && url!=='/404.html' && !/^\/(?:[\w-]+(?:\/[\w-]+)*)?$/.test(url))
      throw Error('Invalid static path');
    ex.ex_init();
    if ((url!=='/' || !snapshots) && (!ex.ex_go(write(url)) || read(ex.ex_location())!==url))
      throw Error('Cannot render '+url);
    if (snapshots) {
      snapshots.settle();
      files.set(url,url.includes('?') ? 'snapshots/'+j+'.html' : (url==='/'?'':url.slice(1)+'/')+'index.html');
    }
    if (!ex.ex_ready()) throw Error('Cannot initialize '+url);
    const head=readHead();
    if (documentHtml) {
      const missing=url==='/404.html';
      const document=missing?'404.html':url==='/'?'index.html':url.slice(1)+'/index.html';
      const route=missing?{document,notfound:true}:{document,pattern:url};
      if (head.status!==undefined) route.status=Number(head.status);
      // Literal path aliases redirect to the same canonical publication.
      if (!missing && url!=='/') {
        const pattern=url.replace(/[^/]/g,c=>'%'+c.charCodeAt(0).toString(16).toUpperCase());
        routes.push({document,pattern,redirect:url,status:308});
      }
      routes.push(route);
      documents.set(url,documentHtml(head));
      continue;
    }
    let headings=false;
    const parts=[], hover=new Map();
    for (const i of indices) {
      if (!ex.ex_visible(i) || read(ex.ex_tag(i))==='head') continue;
      const node=describe(ex,read,i);
      if (snapshots && read(ex.ex_nav_key(i))) node.style.position ??= 'relative';
      if (ex.ex_event_mask(i) || (ex.ex_pressable(i) && node.name!=='a'))
        throw Error('Interactive content requires a live page');
      if (node.name==='a') {
        if (!/^\/(?!\/)/.test(node.attrs.href) || node.attrs.href.includes('\\'))
          throw Error('Expected a local route link');
        if (snapshots && node.attrs.role==='link') delete node.attrs.role;
        else node.style.color ??= 'var(--exact-linktext, var(--exact-accent, light-dark(#0b66d6ff, #68a5feff)))';
      }
      // Only visible controls contribute rules on this page. Group
      // identical palettes under one selector and keep all styling in CSS.
      const paint=[];
      for (const key of ['background-color','border-color','color']) {
        const value=node.style['hover-'+key];
        if (value===undefined) continue;
        if (!/^#[a-f\d]{6}([a-f\d]{2})?$/i.test(value)) throw Error('Expected a hexadecimal hover color');
        delete node.style['hover-'+key];
        const color=value.length===7 ? value+'ff' : value;
        if (key==='border-color') {
          for (const side of ['top','right','bottom','left'])
            paint.push('border-'+side+'-color:'+color+'!important');
        } else paint.push(key+':'+color+'!important');
      }
      if (paint.length) {
        const rule=paint.join(';');
        node.attrs['data-exact-control']=i;
        if (!hover.has(rule)) hover.set(rule,[]);
        hover.get(rule).push('[data-exact-control="'+i+'"]');
      }
      if (node.markup==='markdown') node.style.position ??= 'relative';
      if (ex.ex_heading(i)) headings=true;
      const parent=ex.ex_parent(i);
      parts[i]={...node,children:[]};
      if (parent>=0) parts[parent].children.push(parts[i]);
    }
    function render({name,attrs,style,markup,text,children}) {
      // The publisher writes container display after its layout properties.
      const {display,...layout}=style;
      if (display) layout.display=display;
      const styles=Object.entries(layout).map(([k,v])=>k+':'+v+';').join('');
      if (styles) attrs.style=styles;
      const attributes=Object.entries(attrs).map(([k,v])=>' '+k+'="'+escape(v)+'"').join('');
      const body=markup==='markdown'?markdown(text,escape):escape(text);
      return '<'+name+attributes+'>'+body+children.map(render).join('')+'</'+name+'>';
    }
    let paintCss='';
    for (const [paint,controls] of hover) {
      const selector=controls.length>1 ? ':is('+controls.join(',')+')' : controls[0];
      paintCss+='@media (any-hover:hover){'+selector+':not(:disabled,[aria-disabled=true]):hover{'+paint+'}}';
    }
    const css=paintCss+(headings?'@layer{[data-exact-layout=h]{margin-block:0}}':'')+
      'body{margin:0;font:1rem system-ui,sans-serif}';
    const meta=metadataTags(head,escape);
    documents.set(url,'<!doctype html><html lang="'+escape(language)+'"><head><meta charset="utf-8"><title>'+
      escape(head.title)+'</title><meta name="viewport" content="width=device-width,initial-scale=1">'+
      '<link rel="icon" href="data:,"><style>'+css+'</style>'+meta+'</head><body>'+render(parts[0])+'</body></html>');
  }
  if (!documents.has('/')) throw Error('Missing home page');
  for (const [url,html] of documents) {
    if (url==='/') continue;
    let dir='build/web';
    const target=files.get(url) || (url==='/404.html'?'404.html':url.slice(1)+'/index.html');
    const parts=target.split('/'), file=parts.pop();
    for (const segment of parts) {
      dir+='/'+segment;
      if (!lstatSync(dir,{throwIfNoEntry:false})) mkdirSync(dir);
      if (!lstatSync(dir).isDirectory()) throw Error('Invalid output directory');
    }
    atomicWrite(dir+'/'+file,html);
  }
  if (snapshots) atomicWrite('build/web/routes.json',JSON.stringify(Object.fromEntries([...files].sort())));
  if (routes.length) atomicWrite('build/web/routes.json',JSON.stringify(routes));
  return documents.get('/');
}
