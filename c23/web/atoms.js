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

// Pair brackets before interpreting their contents, skipping escaped
// punctuation and code spans. Even a malformed label is visited once.
function brackets(line) {
  const closes=new Map(), stack=[];
  for (let i=0;i<line.length;++i) {
    if (line[i]==='\\') ++i;
    else if (line[i]==='`') i=ticks(line,i).end-1;
    else if (line[i]==='[') stack.push(i);
    else if (line[i]===']' && stack.length) closes.set(stack.pop(),i);
  }
  return closes;
}

// The reader accepts unquoted descriptions and raw balanced parentheses.
// The independent CommonMark pass uses stricter titles and depth limits.
function destination(line,close,strict=false) {
  if (line[close+1]!=='(') return;
  const end=Math.min(line.length,close+4096);
  let p=close+2, depth=0;
  const skip=()=>{while (p<end && /[ \t\r\n]/.test(line[p])) ++p;};
  skip();
  if (!strict) while (p<end && /\s/.test(line[p])) ++p;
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
      if (++depth>32 && strict) return;
    } else if (c===')') {
      if (!depth) break;
      --depth;
    } else if (strict ? /[\0-\x20\x7f]/.test(c) : /\s/.test(c)) break;
  }
  if (p>=end || depth) return;
  const href=decoded(line.slice(begin,p));
  if (angle) ++p;
  const last=p;
  skip();
  if (last!==p && ['"',"'","("].includes(line[p])) {
    const close=line[p]==='('?')':line[p];
    ++p;
    while (p<end && line[p]!==close) {
      if (close===')' && line[p]==='(') break;
      if (line[p]==='\\' && punctuation.test(line[p+1])) ++p;
      ++p;
    }
    if (line[p]===close) { ++p; skip(); }
  }
  if (line[p]!==')' && !angle && !strict) {
    for (p=last;p<end;++p) {
      if (line[p]==='\\') ++p;
      else if (line[p]==='(') ++depth;
      else if (line[p]===')') {
        if (!depth) break;
        --depth;
      }
    }
    const tail=line.slice(last,p).trimEnd();
    if (tail.includes('\n') && !/^["'(]/.test(tail.trimStart())) return;
  }
  if (p<end && line[p]===')') return {href,end:p+1};
}

function bracketAt(line,start,closes) {
  const image=line[start]==='!', open=start+Number(image);
  const close=closes.get(open);
  if (close===undefined) return;
  if (line[close+1]!=='(') {
    if (!image && line[open+1]==='^' && close>open+2) {
      const note=line.slice(open+2,close);
      if (!/\s/.test(note)) return {note,end:close+1};
    }
    return;
  }
  const dest=destination(line,close);
  if (dest) return {...dest,close,image,label:line.slice(open+1,close)};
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
      let text=line.slice(start,close);
      if (text.startsWith(' ') && text.endsWith(' ') && /[^ ]/.test(text)) text=text.slice(1,-1);
      return {text,end:p};
    }
  }
  return {end:start};
}

// Match each closer with its nearest eligible opener. Matching after the
// lexical scan keeps URL paths, code, and link labels out of delimiter runs.
function delimiter(line,i,end,index) {
  const ch=line[i], length=end-i;
  const before=line[i-1]||' ', after=line[end]||' ';
  const punct=c=>punctuation.test(c) || /[^\x00-\x7f\p{L}\p{N}\s]/u.test(c);
  const side=(a,b)=>!/\s/.test(b) && (!punct(b) || /\s/.test(a) || punct(a));
  const left=side(before,after), right=side(after,before);
  const open=left && (ch!=='_' || !right || punct(before));
  const close=right && (ch!=='_' || !left || punct(after));
  return {index,ch,length,total:length,open,close};
}

// Rejoin plain text split only to recognize syntax. Keeping a rejected
// marker in a separate inline box changes kerning and pixel rounding.
function mergeText(nodes,first,join) {
  let fill=first;
  for (let i=first;i<nodes.length;++i) {
    const previous=nodes[fill-1], node=nodes[i];
    if (!node.text && !node.children.length && (node.name==='a' || node.name==='span') &&
        !node.attrs['data-exact-atom']) continue;
    if (fill>first && (!join || join.has(i)) && previous.name==='span' && node.name==='span' &&
        previous.text && node.text && !Object.keys(previous.attrs).length && !Object.keys(node.attrs).length &&
        JSON.stringify(previous.style)===JSON.stringify(node.style)) previous.text+=node.text;
    else nodes[fill++]=node;
  }
  nodes.length=fill;
}

function emphasis(nodes,delims,first,raw) {
  if (!delims.length) return;
  const stack=[], bottoms=new Map(), changes=new Map();
  // Accumulate matched intervals. Nested emphasis should not visit the
  // whole contents of a paragraph for every pair of markers.
  const shift=(i,key,by)=>{
    if (!changes.has(i)) changes.set(i,[0,0,0]);
    changes.get(i)[key]+=by;
  };
  for (const d of delims) {
    const shape=d.ch+Number(d.open)+d.total%3;
    while (d.close && d.length) {
      let i=stack.length-1;
      const base=bottoms.get(shape)||0;
      for (;i>=base;--i) {
        const o=stack[i];
        if (o.ch!==d.ch || !o.open) continue;
        if ((o.close || d.open) && (o.total+d.total)%3===0 && o.total%3) continue;
        break;
      }
      if (i<base) { bottoms.set(shape,stack.length); break; }
      const o=stack[i];
      const take=Math.min(o.length,d.length,2);
      const kind=d.ch==='~' ? 0 : take;
      shift(o.index+1,kind,1);
      shift(d.index,kind,-1);
      o.length-=take;
      d.length-=take;
      stack.length=i+Number(o.length>0);
      for (const [key,n] of bottoms) if (n>stack.length) bottoms.set(key,stack.length);
    }
    if (d.length) stack.push(d);
  }
  const join=new Set();
  for (const d of delims) {
    nodes[d.index].text=d.ch.repeat(d.length);
    if (d.length===d.total) {
      if (raw.has(d.index-1)) join.add(d.index);
      if (raw.has(d.index+1)) join.add(d.index+1);
    }
  }
  const counts=[0,0,0];
  for (let i=first;i<nodes.length;++i) {
    const delta=changes.get(i);
    if (delta) for (let k=0;k<3;++k) counts[k]+=delta[k];
    const style=nodes[i].style;
    if (counts[0]) style['text-decoration']='line-through';
    if (counts[1]) style['font-style']='italic';
    if (counts[2]) style['font-weight']='700';
  }
  mergeText(nodes,first,join);
}

// Angle links use the reader's permissive grammar. CommonMark recognizes
// a narrower set when tracking whether a marked URL is inside a label.
function angleLink(line,i,strict=false) {
  const match=(strict ? /^<([^<>\x00-\x20\x7f]+)>/ : /^<([^>\s]+)>/).exec(line.slice(i,i+4096));
  if (!match) return;
  const raw=match[1];
  const scheme=(strict ? /^[a-zA-Z][a-zA-Z0-9.+-]{1,31}:/ : /^[a-zA-Z0-9.+-]{2,}:.+/).test(raw);
  if (!scheme) {
    if (!raw.includes('@') || raw.startsWith('@') || raw.endsWith('@')) return;
    if (strict) {
      const [local,domain]=raw.split('@',2);
      if (!/^[a-zA-Z0-9.!#$%&'*+/=?^_`{|}~-]+$/.test(local) || raw.indexOf('@')!==raw.lastIndexOf('@') ||
          !domain.split('.').every(p=>/^[a-zA-Z0-9](?:[a-zA-Z0-9-]{0,61}[a-zA-Z0-9])?$/.test(p))) return;
    }
  }
  const text=decoded(raw);
  return {href:scheme ? text : 'mailto:'+text,text,end:i+match[0].length};
}

function trimUrl(line,start,end,all=false) {
  let parens=all ? Infinity : 0;
  if (!all) for (let i=start;i<end;++i) {
    if (line[i]==='(') --parens;
    if (line[i]===')') ++parens;
  }
  while (end>start) {
    const c=line[end-1];
    if (c===')' && parens>0) --parens;
    else if (c===';') {
      let before=end-1;
      while (before>start && /[a-z0-9]/i.test(line[before-1])) --before;
      if (before<end-1 && line[before-1]==='&') end=before;
    } else if (!/[?!.:,*_~'"]/.test(c)) break;
    --end;
  }
  return end;
}

// GFM authority, including a numeric port and optional user information.
// Underscores are disallowed in either of the final two host labels.
function markedAuthority(line,start,end,floor) {
  if (!/[a-z0-9]/i.test(line[start])) return false;
  let u=start;
  while (u<end && (/[a-z0-9.:%!$&'()+,;=-]/i.test(line[u]) ||
    (line[u]==='_' && u+1<end && /[a-z0-9]/i.test(line[u-1]) && /[a-z0-9]/i.test(line[u+1])))) ++u;
  const host=u<end && line[u]==='@' ? u+1 : start;
  function port(h,marks) {
    let p=h;
    while (p<end && /[a-z0-9_.-]/i.test(line[p])) ++p;
    while (p>h && p>floor && line[p-1]==='.') --p;
    const labels=line.slice(h,p).split('.');
    if (!labels.every((s,i)=>/^[a-z0-9]/i.test(s) && (i<labels.length-2 || !s.includes('_')))) return;
    if (p<end && line[p]===':') {
      if (++p>=end || !/[0-9]/.test(line[p])) return;
      while (p<end && /[0-9]/.test(line[p])) ++p;
    }
    while (p<end && line[p]==='\\') ++p;
    if (p>=floor || /[/?#]/.test(line[p]) || (marks && /[*~]/.test(line[p]))) return p;
  }
  const stop=port(host,host===start);
  if (stop===undefined) return false;
  if (stop>=floor || !/[*~]/.test(line[stop])) return true;
  for (let p=stop;p<floor && !/[/?#]/.test(line[p]);++p)
    if (line[p]==='@') return host===start && port(p+1,false)!==undefined;
  return true;
}

function implicit(line,i,context) {
  const prefix=line.startsWith('https://',i) ? 8 : line.startsWith('http://',i) ? 7 : 0;
  if (!prefix) return;
  const start=i+prefix;
  let cursor=start, note=false;
  while (cursor<line.length && !/[\s<>]/.test(line[cursor])) {
    if (context) {
      const c=line[cursor], next=line[cursor+1];
      if (c==='\\' && /[\\!`<]/.test(next)) {
        if (next==='<' && (angleLink(line,cursor+1) || angleLink(line,cursor+1,true))) break;
        if (next==='`' && line[cursor+2]==='`' && ticks(line,cursor+2).text!==undefined) break;
        if (next==='!' && line[cursor+2]==='[') {
          const link=bracketAt(line,cursor+2,context.closes);
          if (link || context.strict(cursor+2)) { note=!!link?.note; break; }
        }
        cursor+=next==='<' ? 1 : 2;
        continue;
      }
      if (c==='`') {
        const run=ticks(line,cursor);
        if (run.text!==undefined) break;
        cursor=run.end;
        continue;
      }
      if (c==='[' || (c==='!' && next==='[')) {
        const link=bracketAt(line,cursor,context.closes);
        if (link || context.strict(cursor)) { note=!!link?.note; break; }
      }
    }
    ++cursor;
  }
  const end=trimUrl(line,start,cursor);
  if (end<=start) return;
  if (context) {
    const floor=trimUrl(line,start,cursor,true);
    if (floor<=start || !markedAuthority(line,start,note?cursor:floor,floor) ||
        (floor!==end && !markedAuthority(line,start,note?cursor:end,end))) return;
  }
  const text=line.slice(i,end);
  return {href:text,text,end};
}

// Exact may consume a wider URL or link than CommonMark. Track a second
// structural cursor so a backtick or bracket swallowed by the wider URL
// still protects subsequent marked text against accidental autolinking.
function markedLinks(line,closes) {
  let strict;
  function scan(context) {
    const links=new Map(), stack=[];
    let floor=0;
    for (let i=0;i<line.length;) {
      const c=line[i];
      if (c==='\\' && punctuation.test(line[i+1])) { i+=2; continue; }
      if (c==='`') { i=ticks(line,i).end; continue; }
      if (c==='<') {
        const angle=angleLink(line,i,true);
        if (angle) { floor=stack.length; i=angle.end; continue; }
      } else if (c==='!' && line[i+1]==='[') {
        stack.push({at:i,image:true});
        i+=2;
        continue;
      } else if (c==='[') stack.push({at:i});
      else if (c===']' && stack.length) {
        const {at,image}=stack.pop();
        const active=image || stack.length>=floor;
        floor=Math.min(stack.length,floor);
        const dest=active && destination(line,i,true);
        if (dest) {
          if (!image) floor=stack.length;
          if (!context) links.set(at,dest);
          i=dest.end;
          continue;
        }
      } else if (context && !stack.length && c==='h' && (!i || /[\s(*_~]/.test(line[i-1]))) {
        const link=implicit(line,i,context);
        if (link) { links.set(i,link); i=link.end; continue; }
      }
      ++i;
    }
    return links;
  }
  return scan({closes,strict:i=>(strict??=scan()).has(i)});
}

function ordinal(reader,label) {
  if (!reader.notes.has(label)) reader.notes.set(label,reader.notes.size+1);
  return '['+reader.notes.get(label)+']';
}
const noteStyle={'font-size':'0.75em',opacity:'0.62'};
function inline(parent,line,offset,reader,style={},level=0,target) {
  const {kinds,press}=reader, first=parent.children.length;
  const closes=brackets(line), delims=[], raw=new Set();
  const links=!level && /[*_~]https?:\/\//.test(line) ? markedLinks(line,closes) : null;
  let start=0;
  const draw=(text,look=style,url=target)=>{
    for (const [i,part] of text.split('\n').entries()) {
      if (i) child(parent,'br');
      if (part) {
        const run=piece(parent,part,look,url);
        if (url!==undefined && look!==noteStyle) delete run.style.opacity;
      }
    }
  };
  const flush=end=>{
    if (end>start) {
      const from=parent.children.length;
      draw(decoded(line.slice(start,end)));
      raw.add(from);
      raw.add(parent.children.length-1);
    }
  };
  for (let i=0;i<line.length;) {
    const c=line[i];
    if (c==='\\' && punctuation.test(line[i+1])) {
      flush(i);
      start=i;
      i+=2;
      continue;
    }
    if ((!level && c==='h') || c==='<') {
      const link=c==='<' ? angleLink(line,i) : (!i || /[\s(]/.test(line[i-1])) ? implicit(line,i) : links?.get(i);
      if (link && reader.inert) { reader.literal=true; return; }
      if (link) {
        flush(i);
        draw(link.text,style,safeLink(link.href) ? link.href : '');
        start=i=link.end;
        continue;
      }
    }
    if (level<32 && (c==='[' || (c==='!' && line[i+1]==='['))) {
      const link=bracketAt(line,i,closes);
      if (link) {
        flush(i);
        const {label,href,end,image,close,note}=link;
        if (reader.inert) {
          reader.literal=true;
          return;
        }
        if (note) {
          draw(ordinal(reader,note),noteStyle,'');
          start=i=end;
          continue;
        }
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
        } else {
          const url=safeLink(href) ? href.trim() : '';
          // The source brackets remain visible when a soft break splits
          // the destination. The label still owns the link interaction.
          const broken=line.slice(close,end).includes('\n');
          if (broken) draw(image ? '![' : '[');
          if (image) draw(decoded(label),style,target ? url : '');
          else inline(parent,label,offset+i+1,reader,style,level+1,url);
          if (broken) draw(line.slice(close,end));
        }
        start=i=end;
        continue;
      }
    }
    if (c==='`') {
      const code=ticks(line,i);
      if (code.text!==undefined) {
        flush(i);
        const scale=parseFloat(style['font-size']||1);
        const look={...style,...mono,'font-size':(Math.round(scale*920)/1000)+'em'};
        delete look.opacity;
        draw(code.text,look);
        start=code.end;
      }
      i=code.end;
    } else if (c==='*' || c==='_' || c==='~') {
      let end=i+1;
      while (line[end]===c) ++end;
      if (c!=='~' || end-i===2) {
        flush(i);
        delims.push(delimiter(line,i,end,parent.children.length));
        draw(line.slice(i,end));
        start=end;
      }
      i=end;
    } else ++i;
  }
  flush(line.length);
  emphasis(parent.children,delims,first,raw);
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
      // A tab advances to the next four-column stop, including quote prefixes.
      const advance=(n,c)=>c==='\t' ? n+4-n%4 : n+1;
      const prefix=[...list[1]].reduce(advance,raw.length-line.length)+list[2].length;
      const width=[...list[3]].reduce(advance,prefix)-prefix;
      line=line.slice(width>4 ? list[1].length+list[2].length+1 : list[0].length);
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

// A standalone embed is published as the complete original link, without
// fetching a player, thumbnail or third-party script.
function embed(text) {
  const match=/^https?:\/\/([^/]+)\/(\S+)$/.exec(text);
  if (!match || !safeLink(text)) return false;
  const host=match[1].toLowerCase().replace(/^(?:www|m|mobile)\./,'');
  const [path,query='']=match[2].split('?',2);
  const [a,b,c]=path.split('/').filter(Boolean);
  const identifier=s=>s && /^[A-Za-z0-9_-]/.test(s);
  if (['youtu.be','vt.tiktok.com','vm.tiktok.com'].includes(host)) return identifier(a);
  if (['youtube.com','youtube-nocookie.com'].includes(host)) return a==='watch' && !b ?
    /(?:^|&)v=[a-zA-Z0-9_-]/.test(query.split('#')[0]) : ['shorts','embed','live'].includes(a) && identifier(b);
  if (host==='instagram.com') return ['p','reel','tv'].includes(a) && identifier(b);
  if (host==='tiktok.com') return a?.startsWith('@') && b==='video' && /^\d+$/.test(c);
  return ['x.com','twitter.com'].includes(host) && b==='status' && /^\d+$/.test(c);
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

export function markdownNodes(source,table,press,inert=false) {
  const kinds=new Map((table ? JSON.parse(table) : []).map(row=>[row.link,row]));
  const reader={kinds,press,inert,notes:new Map(),definitions:[]};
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
      if (!lines[0].line && block!==rows.at(-1)) child(child(parent,'span'),'br');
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
      else if (kind==='table') {
        // Cells have independent inline syntax. Keep separators visible.
        const first=parent.children.length;
        let start=0;
        for (let j=0;j<line.length;++j) if (line[j]==='|' && line[j-1]!=='\\') {
          inline(parent,line.slice(start,j),at+start,reader,style);
          piece(parent,'|',style);
          start=j+1;
        }
        inline(parent,line.slice(start),at+start,reader,style);
        mergeText(parent.children,first);
      } else if (kind==='body' && !bars && content.length===1 && embed(line))
        piece(parent,line,style,line);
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
  return reader.literal ? null : out.children;
}

export function atomMarkdown(el,source,table,press,inert=false) {
  let rest='';
  if (inert) {
    // The live reader formats only complete lines within its UTF-8 budget.
    const {read}=new TextEncoder().encodeInto(source,new Uint8Array(16384));
    if (read<source.length) {
      let end=source.lastIndexOf('\n',read);
      while (end>0 && source[end-1]==='\n') --end;
      if (end<=0 || !source.slice(0,end).trim()) {
        el.textContent=source;
        return;
      }
      rest=source.slice(end);
      source=source.slice(0,end);
    }
  }
  function render({name,attrs,text,style,children}) {
    const element=document.createElement(name);
    for (const [key,value] of Object.entries(attrs)) element.setAttribute(key,value);
    for (const [key,value] of Object.entries(style)) element.style.setProperty(key,value);
    if (text) element.textContent=text;
    for (const node of children) element.append(render(node));
    return element;
  }
  const nodes=markdownNodes(source,table,press,inert);
  if (!nodes) {
    el.textContent=source+rest;
    return;
  }
  const fragment=document.createDocumentFragment();
  for (const node of nodes) fragment.append(render(node));
  if (rest) {
    const literal=document.createElement('span');
    literal.style.whiteSpace='pre-wrap';
    literal.textContent=rest;
    fragment.append(literal);
  }
  el.replaceChildren(fragment);
}
