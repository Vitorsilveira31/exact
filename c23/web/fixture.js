import {headReader,headTags} from './head.js';

export function content(ex,read,title,items) {
  const readHead=headReader(ex,read,title,items);
  let location;
  function update() {
    const head=readHead();
    if (document.head.querySelector('title')?.text!==head.title) document.title=head.title;
    for (const [key,tag,attr,name,field] of headTags) {
      let el=document.head.querySelector(tag+'['+attr+'="'+name+'"]');
      if (head[key]===undefined) {
        el?.remove();
        continue;
      }
      if (!el) {
        el=document.createElement(tag);
        el.setAttribute(attr,name);
        document.head.append(el);
      }
      if (el.getAttribute(field)!==head[key]) el.setAttribute(field,head[key]);
    }
    const next=read(ex.ex_location());
    if (next===location) return;
    const hash=next.indexOf('#');
    if (hash>=0) {
      let id=next.slice(hash+1);
      try { id=decodeURIComponent(id); } catch {}
      document.getElementById(id)?.scrollIntoView();
    } else if (location!==undefined) window.scrollTo(0,0);
    location=next;
  }
  // The article uses fenced code blocks. Project each line as a monospace
  // span and preserve the line breaks without interpreting any embedded HTML.
  function markdown(el,text) {
    const lines=text.split('\n');
    if (lines[0]!=='```' || lines.at(-1)!=='```') {
      el.textContent=text;
      return;
    }
    el.style.position='relative';
    el.replaceChildren();
    for (let i=1;i<lines.length-1;i++) {
      if (i>1) el.append(document.createElement('br'));
      const line=document.createElement('span');
      line.style.fontFamily='ui-monospace,monospace';
      line.textContent=lines[i];
      el.append(line);
    }
  }
  return { update, markdown };
}
