// Markdown links are first matched against the application's declarations.
// The source and offsets follow the original UTF-16 string. Never resolve
// an atom destination as a browser URL or parse its label as HTML.
const punctuation=/[!-/:-@[-`{-~]/;
function unescapeText(s) {
  return s.replace(/\\([!-/:-@[-`{-~])/g,'$1');
}

function destination(raw) {
  const named={amp:'&',lt:'<',gt:'>',quot:'"',apos:"'"};
  return unescapeText(raw).replace(/&(amp|lt|gt|quot|apos|#[0-9]{1,7}|#[xX][0-9a-fA-F]{1,6});/g,
    (match,key)=>{
      if (key[0]!=='#') return named[key];
      const n=Number(key.slice(1).replace(/^[xX]/,'0x'));
      return n>0 && n<=0x10ffff && !(n>=0xd800 && n<=0xdfff) ? String.fromCodePoint(n) : match;
    });
}

// Bound lookahead on malformed brackets. Honor escapes, nested parentheses,
// angle-delimited destinations and optional inline link titles.
function linkAt(line,start) {
  const image=line[start]==='!', a=start+(image?2:1);
  if (line[a-1]!=='[') return;
  const end=Math.min(line.length,start+4096);
  let p=a, depth=1;
  for (;p<end;++p) {
    if (line[p]==='\\') ++p;
    else if (line[p]==='[' && ++depth>32) return;
    else if (line[p]===']' && !--depth) break;
  }
  if (line[p+1]!=='(' || depth) return;
  const label=line.slice(a,p);
  p+=2;
  const skip=()=>{while (p<end && /[ \t]/.test(line[p])) ++p;};
  skip();
  const angle=line[p]==='<';
  if (angle) ++p;
  const begin=p;
  for (;p<end;++p) {
    const c=line[p];
    if (c==='\\' && punctuation.test(line[p+1])) { ++p; continue; }
    if (angle) {
      if (c==='<') return;
      if (c==='>') break;
    } else if (c==='(') {
      if (++depth>32) return;
    } else if (c===')') {
      if (!depth) break;
      --depth;
    } else if (/\s/.test(c)) break;
  }
  if (p>=end || depth) return;
  const href=destination(line.slice(begin,p));
  if (angle) ++p;
  const last=p;
  skip();
  if (last!==p && ['"',"'","("].includes(line[p])) {
    const close=line[p]==='('?')':line[p];
    ++p;
    while (p<end && line[p]!==close) {
      if (line[p]==='\\') ++p;
      ++p;
    }
    ++p;
    skip();
  }
  if (p<end && line[p]===')') return {image,label,href,end:p+1};
}

// Match web/src/markup.rs. Ordinary links may use a relative path or the
// browser's public link schemes. Untrusted URLs keep only their words.
function safeLink(href) {
  if (!href || /\p{Cc}|^ *[/\\]{2}/u.test(href)) return false;
  if (/^ *[^/?#\\:]*:/.test(href) && !/^ *(?:https?|mailto|tel):/i.test(href)) return false;
  try {
    return ['http:','https:','mailto:','tel:'].includes(new URL(href,'https://markup.invalid/').protocol);
  } catch { return false; }
}

// The publisher and the live DOM use the same names, attributes and
// escaped text. Only the small set of tags below can enter this tree.
function child(parent,name,style={},text='') {
  const node={name,attrs:{},style:{...style},text,children:[]};
  parent.children.push(node);
  return node;
}
function piece(parent,text,style,href) {
  const span=child(parent,href?'a':'span',style,text);
  if (href) {
    span.attrs.href=href;
    if (/^https?:/i.test(href)) {
      span.attrs.target='_blank';
      span.attrs.rel='external noopener';
    }
  }
  return span;
}
const codeFont={'font-family':'ui-monospace,monospace'};
const mono={'font-size':'0.92em',...codeFont};
function inline(parent,line,offset,kinds,press,style={},level=0) {
  let start=0;
  const flush=end=>{
    if (end>start) piece(parent,unescapeText(line.slice(start,end)),style);
  };
  for (let i=0;i<line.length;) {
    const c=line[i];
    if (c==='\\' && punctuation.test(line[i+1])) { i+=2; continue; }
    if (c==='[' || c==='!') {
      const link=linkAt(line,i);
      if (link) {
        flush(i);
        const {label,href,end,image}=link;
        // A relative link needs a matching AtomFace to become a label.
        const scheme=href.match(/^[A-Za-z][A-Za-z0-9+.-]*:/)?.[0].toLowerCase();
        const atom=kinds.get(scheme);
        const url=!atom && !image && safeLink(href) ? href.trim() : '';
        const text=unescapeText(label.replace(/(\*\*|__|~~|[*_`])(.+?)\1/g,'$2')).trim();
        const span=piece(parent,text,style,url);
        if (atom || url) delete span.style.opacity;
        if (atom) {
          span.attrs['data-exact-atom']=atom.name;
          if (press && atom.role!=='none') {
            span.attrs.role=atom.role;
            span.attrs.tabindex=0;
            span.attrs['data-exact-atom-press']=JSON.stringify([
              atom.name,line.slice(i,end),href,offset+i,offset+end
            ]);
          }
        }
        start=i=end;
        continue;
      }
    }
    if (level<8 && (c==='*' || c==='_' || c==='`' || (c==='~' && line[i+1]==='~'))) {
      let size=1;
      if (c==='`') while (line[i+size]===c) ++size;
      else if (line[i+1]===c) size=2;
      const marker=line.slice(i,i+size);
      const stop=line.indexOf(marker,i+size);
      if (stop>i+size) {
        flush(i);
        const content=line.slice(i+size,stop);
        if (c==='`') piece(parent,content,{...style,...mono});
        else {
          const emphasis=c==='~' ? {'text-decoration':'line-through'} : size===2 ? {'font-weight':'700'} : {'font-style':'italic'};
          inline(parent,content,offset+i+size,kinds,press,{...style,...emphasis},level+1);
        }
        start=i=stop+size;
        continue;
      }
      i+=size;
    } else ++i;
  }
  flush(line.length);
}

export function markdownNodes(source,table,press) {
  const kinds=new Map((table ? JSON.parse(table) : []).map(row=>[row.link,row]));
  const out={children:[]};
  let offset=0,list,quote,fence;
  const lines=source.split('\n');
  for (const [index,raw] of lines.entries()) {
    let line=raw.replace(/\r$/,'');
    const at=offset;
    offset+=raw.length+1;
    const next=lines[index+1];
    const delimiter=/^\s*(```|~~~)/;
    if (delimiter.test(line)) {
      list=quote=null;
      if (fence && next!==undefined) child(child(out,'span'),'br');
      fence=!fence;
      continue;
    }
    if (fence) {
      piece(out,line,codeFont);
      if (next!==undefined && !delimiter.test(next)) child(out,'br');
      continue;
    }
    const heading=/^(#{1,6})[ \t]+/.exec(line);
    const bullet=/^\s*([-*+]|\d+\.)[ \t]+/.exec(line);
    const quotation=/^> ?/.exec(line);
    let parent=out, style={};
    if (!bullet) list=null;
    if (!quotation) quote=null;
    if (heading) {
      const size=heading[1].length;
      parent=child(out,'h'+size,{margin:'0',font:'inherit'});
      style={'font-size':[0,1.6,1.4,1.2,1.1,1,1][size]+'em','font-weight':'700'};
      line=line.slice(heading[0].length);
    } else if (bullet) {
      const ordered=bullet[1].endsWith('.');
      const tag=ordered?'ol':'ul';
      if (list?.name!==tag) {
        list=child(out,tag,{margin:'0',padding:'0 0 0 40px'});
        list.attrs['data-exact-layout']='m';
        if (!ordered) list.style['list-style']="'• '";
      }
      parent=child(list,'li');
      if (ordered) parent.attrs.value=parseInt(bullet[1],10);
      line=line.slice(bullet[0].length);
    } else if (quotation) {
      if (!quote) quote=child(out,'blockquote',{margin:'0'});
      else child(quote,'br');
      parent=quote;
      style={opacity:'0.62'};
      piece(parent,'▎ ',style).attrs['aria-hidden']='true';
      line=line.slice(quotation[0].length);
    }
    inline(parent,line,at+raw.replace(/\r$/,'').length-line.length,kinds,press,style);
    if (next!==undefined && (parent===out || (quotation && !next.startsWith('>'))))
      child(child(parent,'span',line ? {} : {'font-size':'0.5em'}),'br');
  }
  return out.children;
}

export function atomMarkdown(el,source,table,press) {
  function render({name,attrs,text,style,children}) {
    const element=document.createElement(name);
    for (const [key,value] of Object.entries(attrs)) element.setAttribute(key,value);
    for (const [key,value] of Object.entries(style)) element.style.setProperty(key,value);
    if (text) element.textContent=text;
    for (const node of children) element.append(render(node));
    return element;
  }
  const fragment=document.createDocumentFragment();
  for (const node of markdownNodes(source,table,press)) fragment.append(render(node));
  el.replaceChildren(fragment);
}
