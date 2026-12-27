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

function piece(parent,text,style,href) {
  const span=document.createElement(href?'a':'span');
  if (href) {
    span.setAttribute('href',href);
    if (/^https?:/i.test(href)) {
      span.target='_blank';
      span.rel='external noopener';
    }
  }
  span.textContent=text;
  Object.assign(span.style,style);
  parent.append(span);
  return span;
}

const mono={fontSize:'0.92em',fontFamily:'ui-monospace,monospace'};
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
        if (atom || url) span.style.removeProperty('opacity');
        if (atom) {
          span.dataset.exactAtom=atom.name;
          if (press && atom.role!=='none') {
            span.setAttribute('role',atom.role);
            span.tabIndex=0;
            span.dataset.exactAtomPress=JSON.stringify([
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
          const emphasis=c==='~' ? {textDecoration:'line-through'} : size===2 ? {fontWeight:'700'} : {fontStyle:'italic'};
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

export function atomMarkdown(el,source,table,press) {
  const kinds=new Map(JSON.parse(table).map(row=>[row.link,row]));
  const out=document.createDocumentFragment();
  let offset=0,list,quote,fence;
  for (const raw of source.split('\n')) {
    let line=raw.replace(/\r$/,'');
    const at=offset;
    offset+=raw.length+1;
    if (/^\s*(```|~~~)/.test(line)) {
      fence=!fence;
      continue;
    }
    const heading=!fence && /^(#{1,6})[ \t]+/.exec(line);
    const bullet=!fence && /^\s*([-*+]|\d+\.)[ \t]+/.exec(line);
    const quotation=!fence && /^> ?/.exec(line);
    let parent=out, style={};
    if (!bullet) list=null;
    if (!quotation) quote=null;
    if (heading) {
      const size=heading[1].length;
      parent=document.createElement('h'+size);
      Object.assign(parent.style,{margin:'0',font:'inherit'});
      style={fontSize:[0,1.6,1.4,1.2,1.1,1,1][size]+'em',fontWeight:'700'};
      out.append(parent);
      line=line.slice(heading[0].length);
    } else if (bullet) {
      const ordered=bullet[1].endsWith('.');
      const tag=ordered?'ol':'ul';
      if (list?.localName!==tag) {
        list=document.createElement(tag);
        list.dataset.exactLayout='m';
        Object.assign(list.style,{margin:'0',padding:'0 0 0 40px'});
        if (ordered) list.start=parseInt(bullet[1],10);
        else list.style.listStyle="'• '";
        out.append(list);
      }
      parent=document.createElement('li');
      list.append(parent);
      line=line.slice(bullet[0].length);
    } else if (quotation) {
      if (!quote) {
        quote=document.createElement('blockquote');
        quote.style.margin='0';
        out.append(quote);
      } else quote.append(document.createElement('br'));
      parent=quote;
      style={opacity:'0.62'};
      piece(parent,'▎ ',style).setAttribute('aria-hidden','true');
      line=line.slice(quotation[0].length);
    }
    if (fence) piece(parent,line,mono);
    else inline(parent,line,at+raw.replace(/\r$/,'').length-line.length,kinds,press,style);
    if (parent===out && offset<=source.length)
      piece(parent,'',line ? {} : {fontSize:'0.5em'}).append(document.createElement('br'));
  }
  el.replaceChildren(out);
}
