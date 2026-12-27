// Markdown links are first matched against the application's declarations.
// The source and offsets follow the original UTF-16 string. Never resolve
// an atom destination as a browser URL or parse its label as HTML.
const punctuation=/[!-/:-@[-`{-~]/;
// Match the reader's character references. Decode escapes and entities in
// one pass: an escaped ampersand cannot open an entity on a second pass.
const entities={amp:'&',lt:'<',gt:'>',quot:'"',apos:"'",nbsp:'\u00a0',copy:'©',reg:'®',
  trade:'™',hellip:'…',ndash:'–',mdash:'—',lsquo:'‘',rsquo:'’',ldquo:'“',rdquo:'”',
  bull:'•',middot:'·',times:'×',deg:'°',laquo:'«',raquo:'»',larr:'←',rarr:'→',euro:'€',pound:'£'};
function decoded(raw) {
  return raw.replace(/\\([!-/:-@[-`{-~])|&([a-z]{1,8}|#[0-9]{1,7}|#[xX][0-9a-fA-F]{1,6});/g,
    (match,escape,key)=>{
      if (escape) return escape;
      if (key[0]!=='#') return Object.hasOwn(entities,key) ? entities[key] : match;
      const n=Number(key.slice(1).replace(/^[xX]/,'0x'));
      return n>0 && n<=0x10ffff && !(n>=0xd800 && n<=0xdfff) ? String.fromCodePoint(n) : '�';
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
    else if (line[p]==='`') p=ticks(line,p).end-1;
    else if (line[p]==='[' && ++depth>32) return;
    else if (line[p]===']' && !--depth) break;
  }
  if (line[p+1]!=='(' || depth) return;
  const label=line.slice(a,p);
  p+=2;
  const skip=()=>{while (p<end && /\s/.test(line[p])) ++p;};
  skip();
  const angle=line[p]==='<';
  if (angle) ++p;
  const begin=p;
  for (;p<end;++p) {
    const c=line[p];
    if (c==='\\' && punctuation.test(line[p+1])) { ++p; continue; }
    if (angle) {
      if (c==='<' || c==='\r' || c==='\n') return;
      if (c==='>') break;
    } else if (c==='(') {
      if (++depth>32) return;
    } else if (c===')') {
      if (!depth) break;
      --depth;
    } else if (/\s/.test(c)) break;
  }
  if (p>=end || depth) return;
  const href=decoded(line.slice(begin,p));
  if (angle) ++p;
  const last=p;
  skip();
  if (line.slice(last,p).includes('\n') && !['"',"'","(",")"].includes(line[p])) return;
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
  // Exact also accepts an unquoted description after the first word.
  if (!angle && p!==last && line[p]!==')') {
    for (;p<end;++p) {
      if (line[p]==='\\') ++p;
      else if (line[p]==='(') ++depth;
      else if (line[p]===')') {
        if (!depth) break;
        --depth;
      }
    }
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
// A backtick span closes on an equally long run. A shorter sequence
// remains literal code, including any links and other punctuation in it.
function ticks(line,at) {
  let width=1;
  while (line[at+width]==='`') ++width;
  const start=at+width, limit=Math.min(line.length,start+4096);
  for (let p=start;p<limit;) {
    if (line[p]!=='`') { ++p; continue; }
    const close=p;
    while (line[p]==='`') ++p;
    if (p-close===width) {
      let text=line.slice(start,close).replaceAll('\n',' ');
      if (text.startsWith(' ') && text.endsWith(' ') && text.trim()) text=text.slice(1,-1);
      return {text,end:p};
    }
  }
  return {end:start};
}

// Underscores between letters are part of the word. At punctuation,
// decide whether each marker run borders the text on its left or right.
function borders(before,after,underscore) {
  const space=c=>!c || /\s/.test(c);
  const punct=c=>c && /[\p{P}\p{S}]/u.test(c);
  return !space(after) && (space(before) || punct(before) || (!underscore && !punct(after)));
}
function emphasis(line,i) {
  const c=line[i];
  let width=1;
  while (line[i+width]===c) ++width;
  const start=i+width, limit=Math.min(line.length,start+4096);
  if ((c==='~' ? width!==2 : width>3) || !borders(line[i-1],line[start],c==='_'))
    return {end:start};
  for (let j=start;j<limit;) {
    if (line[j]==='\\') { j+=2; continue; }
    if (line[j]==='`') { j=ticks(line,j).end; continue; }
    // Delimiters inside a marked URL belong to its path.
    if (line[j]==='h' && (j===start || /\s/.test(line[j-1]))) {
      const link=implicit(line,j,j===start);
      if (link) {
        const stop=link.text.search(/[*_~]+(?=[\[\]!\\\\])/);
        j=stop<0 ? link.end : j+stop;
        continue;
      }
    }
    if (line[j]==='[' || line[j]==='!') {
      const link=linkAt(line,j);
      if (link) { j=link.end; continue; }
    }
    if (line[j]!==c) { ++j; continue; }
    let end=j+1;
    while (line[end]===c) ++end;
    if (end-j>=width && borders(line[end],line[j-1],c==='_')) {
      const style={};
      if (c==='~') style['text-decoration']='line-through';
      else {
        if (width>1) style['font-weight']='700';
        if (width!==2) style['font-style']='italic';
      }
      return {start,end,style,text:line.slice(start,end-width)};
    }
    j=end;
  }
  return {end:start};
}

// Angle links accept URI schemes and email addresses. Plain text accepts
// only lowercase http(s) URLs. Keep a balanced closing parenthesis in a URL.
function implicit(line,i,wrapped=false) {
  if (line[i]==='<') {
    const match=/^<([^<>\s]+)>/.exec(line.slice(i,i+4096));
    if (!match) return;
    const text=decoded(match[1]);
    const href=/^[A-Za-z][A-Za-z0-9.+-]{1,31}:/.test(text) ? text :
      /^[^\s@]+@[A-Za-z0-9.-]+$/.test(text) ? 'mailto:'+text : '';
    if (href) return {href,text,end:i+match[0].length};
  } else if ((!i || /[\s(*_~]/.test(line[i-1])) &&
      (line.startsWith('https://',i) || line.startsWith('http://',i))) {
    let end=i, depth=0;
    while (end<line.length && !/[\s<>]/.test(line[end])) {
      if (line[end]==='(') ++depth;
      if (line[end]===')') --depth;
      ++end;
    }
    while (end>i) {
      const c=line[end-1];
      if (c===')' && depth<0) ++depth;
      else if (!/[?!.:,*_~'";]/.test(c)) break;
      --end;
    }
    if (line[end]===';') {
      const entity=/&[a-z0-9]+$/i.exec(line.slice(i,end));
      if (entity) end=i+entity.index;
    }
    const text=line.slice(i,end);
    if (text.length<=text.indexOf('/')+2) return;
    if ((wrapped || (i && /[*_~]/.test(line[i-1]))) && !markedAuthority(text)) return;
    return {href:text,text,end};
  }
}

// A URL next to an emphasis marker follows the stricter host grammar
// used by the original reader. In particular, a snake_case word cannot
// make the last two domain labels into a link.
function markedAuthority(url) {
  const authority=url.slice(url.indexOf('/')+2).split(/[/?#]/,1)[0];
  const [user,host,...more]=authority.split('@');
  if (more.length || (host!==undefined && (!/^[a-z0-9][a-z0-9.:%!$&'()+,;=*_~-]*$/i.test(user) ||
      /_[^a-z0-9]|[^a-z0-9]_|_$/i.test(user)))) return false;
  const domain=(host??user.split(/[*~]/,1)[0]).replace(/\\+$/,'').replace(/:\d+$/,'');
  const labels=domain.split('.');
  return labels.every((label,i)=>/^[a-z0-9][a-z0-9_-]*$/i.test(label) &&
    (i<labels.length-2 || !label.includes('_')));
}

function ordinal(reader,label) {
  if (!reader.notes.has(label)) reader.notes.set(label,reader.notes.size+1);
  return '['+reader.notes.get(label)+']';
}
const noteStyle={'font-size':'0.75em',opacity:'0.62'};
function inline(parent,line,offset,reader,style={},level=0,target,inLabel=false) {
  const {kinds,press}=reader;
  let start=0, brackets=0;
  const track=fragment=>{
    for (let j=0;j<fragment.length;++j) {
      if (fragment[j]==='\\') ++j;
      else if (fragment[j]==='[') ++brackets;
      else if (fragment[j]===']' && brackets) --brackets;
    }
  };
  const draw=(text,look=style,url=target)=>{
    for (const [i,part] of text.split('\n').entries()) {
      if (i) child(parent,'br');
      if (part) {
        const run=piece(parent,part,look,url);
        if (url) delete run.style.opacity;
      }
    }
  };
  const flush=end=>{
    if (end>start) draw(decoded(line.slice(start,end)));
  };
  for (let i=0;i<line.length;) {
    const c=line[i];
    if (c==='\\' && punctuation.test(line[i+1])) {
      flush(i);
      start=i;
      i+=2;
      continue;
    }
    if ((target===undefined && c==='h') || c==='<') {
      const wrapped=!i && level>0;
      const link=!(wrapped && inLabel) && implicit(line,i,wrapped);
      if (link) {
        flush(i);
        draw(link.text,style,safeLink(link.href) ? link.href : '');
        track(link.text);
        start=i=link.end;
        continue;
      }
    }
    if (c==='[' && line[i+1]==='^') {
      const note=/^\[\^([^\]\s]+)\](?!\()/.exec(line.slice(i,i+4096));
      if (note) {
        flush(i);
        draw(ordinal(reader,note[1]),noteStyle);
        i+=note[0].length;
        start=i;
        continue;
      }
    }
    if (level<8 && (c==='[' || c==='!')) {
      const link=linkAt(line,i);
      if (link) {
        flush(i);
        const {label,href,end,image}=link;
        track(line.slice(i,end));
        const scheme=href.match(/^[A-Za-z][A-Za-z0-9+.-]*:/)?.[0].toLowerCase();
        const atom=kinds.get(scheme);
        if (atom) {
          const text=decoded(label.replace(/(\*\*|__|~~|[*_`])(.+?)\1/g,'$2')).trim();
          const span=piece(parent,text,style);
          delete span.style.opacity;
          span.attrs['data-exact-atom']=atom.name;
          if (press && atom.role!=='none') {
            span.attrs.role=atom.role;
            span.attrs.tabindex=0;
            span.attrs['data-exact-atom-press']=JSON.stringify([
              atom.name,line.slice(i,end),href,offset+i,offset+end
            ]);
          }
        } else if (image) draw(decoded(label));
        else inline(parent,label,offset+i+1,reader,style,level+1,safeLink(href)?href.trim():'');
        start=i=end;
        continue;
      }
    }
    if (c==='[') ++brackets;
    if (c===']' && brackets) --brackets;
    if (c==='`') {
      const code=ticks(line,i);
      if (code.text!==undefined) {
        flush(i);
        const scale=parseFloat(style['font-size']||1);
        draw(code.text,{...style,...mono,'font-size':(Math.round(scale*920)/1000)+'em'});
        start=code.end;
      }
      i=code.end;
    } else if (level<8 && (c==='*' || c==='_' || c==='~')) {
      const run=emphasis(line,i);
      if (run.style) {
        flush(i);
        inline(parent,run.text,offset+run.start,reader,{...style,...run.style},level+1,target,inLabel || (brackets>0 && line.indexOf(']',run.end)>=0));
        start=run.end;
      }
      i=run.end;
    } else ++i;
  }
  flush(line.length);
}

// Offsets always refer to the unmodified Contract text. In particular,
// removing a quote prefix or CR in a CRLF pair must not move an atom.
function blocks(source) {
  const result=[];
  let offset=0, blank=false, fence;
  const lines=source.split('\n');
  if (lines.at(-1)==='') lines.pop();
  for (const [index,raw] of lines.entries()) {
    const end=offset+raw.length-Number(raw.endsWith('\r'));
    offset+=raw.length+1;
    let line=raw.replace(/\r$/,'');
    if (!blank && result.at(-1)?.kind==='table' && line.includes('|')) {
      result.at(-1).lines.push({line,at:end-line.length});
      continue;
    }
    const delimiter=/^ {0,3}(`{3,}|~{3,})(.*)$/.exec(line);
    if (fence) {
      if (delimiter && delimiter[1].startsWith(fence) && !delimiter[2].trim()) fence=null;
      else result.at(-1).lines.push({line});
      continue;
    }
    if (delimiter && (delimiter[1][0]==='~' || !delimiter[2].includes('`'))) {
      fence=delimiter[1];
      result.push({kind:'code',quote:0,lines:[]});
      blank=false;
      continue;
    }
    let quote=0;
    for (let marker;quote<255 && (marker=/^ {0,3}> ?/.exec(line));++quote)
      line=line.slice(marker[0].length);
    if (!line.trim()) { blank=true; continue; }
    const prev=result.at(-1);
    const continued=!blank && prev && ['body','item','note'].includes(prev.kind);
    const definition=/^\[\^([^\]\s]+)\]: */.exec(line);
    const heading=/^ {0,3}(#{1,6})(?:[ \t]+|$)/.exec(line);
    const list=/^([ \t]*)([-*+]|\d{1,9}[.)])([ \t]+|$)/.exec(line);
    const block={kind:'body',quote,blank,lines:[]};
    if (heading) {
      block.kind='heading';
      block.size=heading[1].length;
      line=line.slice(heading[0].length);
    } else if (/^([-*_])\1{2,}$/.test(line.trim().replace(/[ \t]/g,''))) {
      block.kind='rule';
      line='──────────';
    } else if (definition) {
      block.kind='note';
      block.label=definition[1];
      line=line.slice(definition[0].length);
    } else if (list && !(continued && prev.quote===quote && prev.kind==='body' &&
        (!list[3] || (/^\d/.test(list[2]) && parseInt(list[2],10)!==1)))) {
      block.kind='item';
      block.depth=Math.min(255,Math.floor(list[1].replaceAll('\t','  ').length/2));
      block.number=/^\d/.test(list[2]) ? list[2] : '';
      line=line.slice(list[3].length>4 ? list[1].length+list[2].length+1 : list[0].length);
      const mark=!block.number && /^\[([xX ])\](?:[ \t]|$)/.exec(line);
      if (mark) {
        block.task=mark[1]===' ' ? '☐ ' : '☑ ';
        line=line.slice(mark[0].length);
      }
    } else if (!quote && line.includes('|') && tableRule(lines[index+1])) {
      block.kind='table';
    } else if (continued && (!quote || quote===prev.quote)) {
      line=line.trimStart();
      prev.lines.push({line,at:end-line.length});
      continue;
    }
    block.lines.push({line,at:end-line.length});
    result.push(block);
    blank=false;
  }
  return result;
}

function tableRule(line) {
  const rule=line?.trim();
  return rule && rule.includes('|') && rule.includes('-') && /^[-|: ]+$/.test(rule);
}

const barStyle={opacity:'0.62'};
function gap(parent) {
  child(child(parent,'span',{'font-size':'0.5em'}),'br');
}
function listItem(parent,stack,block,bars,space) {
  const {depth,number,task}=block;
  const name=number ? 'ol' : 'ul';
  while (stack.length && stack.at(-1).depth>depth) stack.pop();
  const same=stack.at(-1)?.depth===depth && stack.pop();
  const above=stack.at(-1);
  if (above) parent=above.item;
  const continuing=same && same.list.name===name;
  if (space) gap(continuing ? child(same.item,'div') : above ? child(parent,'div') : parent);
  let list;
  if (continuing) list=same.list;
  else {
    const indent=40*(depth-(above?.depth??-1));
    list=child(parent,name,{margin:'0',padding:'0 0 0 '+indent+'px'});
    if (above) list.style['text-indent']='0';
  }
  const previous=list.children.at(-1);
  const item=child(list,'li');
  stack.push({depth,list,item});
  const n=parseInt(number,10);
  if (number && (n!==list.children.length || previous?.attrs.value!==undefined)) item.attrs.value=n;
  const small=!number && !task && depth>1;
  const symbol=task || (number ? number+' ' : small ? '▪ ' : depth ? '◦ ' : '• ');
  // A task, quote prefix or small bullet needs a marker on the first
  // line. Other items can use their list's ordinary outside marker.
  const inside=small || task || bars;
  if (inside) {
    item.attrs['data-exact-layout']='i';
    const marker=child(item,'span',small ? {'font-size':'0.75em'} : {});
    if (bars) piece(marker,bars).attrs['aria-hidden']='true';
    child(marker,'span').attrs.role='none';
  } else {
    list.attrs['data-exact-layout']='m';
    if (!number) list.style['list-style']="'"+symbol+"'";
  }
  if ((inside || number) && symbol!==n+'. ') item.style['list-style']="'"+symbol+"'";
  return item;
}

export function markdownNodes(source,table,press) {
  const kinds=new Map((table ? JSON.parse(table) : []).map(row=>[row.link,row]));
  const reader={kinds,press,notes:new Map(),definitions:[]};
  const out={children:[]}, quotes=[out], lists=[];
  let previous;
  const rows=blocks(source);
  for (const block of rows) {
    const {kind,size,quote,lines}=block;
    const item=kind==='item', bars='▎ '.repeat(quote);
    if (previous && !['item','heading'].includes(previous.kind) && previous.lines.length)
      child(child(previous.parent,'span'),'br');
    const space=previous && !(item && previous.kind==='item' && !block.blank) &&
      !(kind==='code' && previous.kind==='code');
    if (!item || previous?.quote!==quote) lists.length=0;
    quotes.length=Math.min(quotes.length,quote+1);
    let parent=quotes.at(-1);
    if (space && (!item || previous.kind!=='item' || previous.quote!==quote)) gap(parent);
    while (quotes.length<=quote) {
      parent=child(parent,'blockquote',{margin:'0'});
      quotes.push(parent);
    }
    let style=quote || kind==='rule' ? barStyle : kind==='table' ? codeFont : {};
    if (item) {
      parent=listItem(parent,lists,block,bars,space && previous.kind==='item' && previous.quote===quote);
    } else if (kind==='heading') {
      parent=child(parent,'h'+size,{margin:'0',font:'inherit'});
      style={...style,'font-weight':'700'};
      if (size<=4) style['font-size']=[0,1.6,1.4,1.2,1.1][size]+'em';
      if (!lines[0].line && !bars && block!==rows.at(-1)) child(child(parent,'span'),'br');
    }
    block.parent=parent;
    // A label, code span or destination can span a soft line break.
    // Atom presses still need the original per-line source offsets.
    const wrap=lines.length>1 && !kinds.size && !bars && (kind==='item' || kind==='body');
    const content=wrap ? [{line:lines.map(x=>x.line).join('\n'),at:lines[0].at}] : lines;
    for (const [i,{line,at}] of content.entries()) {
      if (i) child(parent,'br');
      if (kind==='code') piece(parent,line,codeFont);
      else {
        if (!item && bars) piece(parent,bars,barStyle).attrs['aria-hidden']='true';
        if (!i && kind==='note') reader.definitions.push([piece(parent,'',noteStyle),block.label]);
        inline(parent,line,at,reader,style);
      }
    }
    previous=block;
  }
  // Referenced notes take their numbers in reading order. Assign
  // unreferenced definitions only after the final inline reference.
  for (const [node,label] of reader.definitions) node.text=ordinal(reader,label)+' ';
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
