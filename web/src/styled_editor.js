/*read{*/// The reader supplies the styles. Preserve source whitespace between runs,
// with only the source engine's hidden and replaced ranges elided.
function editorRuns(field){
  const source=field.value,plain=()=>[[0,source.length,source,'']];
  field._pairs=[];field._lines=field._indents=null;
  if(!source)return [];
  if(!liveReader/*atoms{*/?.parse||field._atoms?.plain/*}else{*//*}atoms*/)return plain();
  const value=readerPart(source,65536),rows=value!==undefined&&liveMarkdown(value,'editor',3);
  if(!rows)return plain();
  const [syntax,pairs,content]=editorFacts({value},'projection');
  const pieces=[
    ...syntax.h.map(([a,b])=>[a,b,'','']),
    ...syntax.r.map(([a,b,k,t])=>[a,b,['•','☐','☑','────────',t][k],'']),
    ...rows.filter(row=>row.range.length).map(({range:[a,b],attrs})=>
      [a,b,source.slice(a,b),attrs.style+(attrs.href?'text-decoration:underline;':'')])
  ].sort((a,b)=>a[0]-b[0]);
  const runs=[];
  let last=0,next=0;
  // The level of an item draws its indentation in place of the spaces after any quote markers.
  const indents=syntax.p.filter(isItem).map(([a,b])=>{
    const [all,quote]=source.slice(a,b).match(/^((?:\s*>)*(?<=>) ?|)\s*/);
    return [a+quote.length,a+all.length];
  });
  const lines=editorLines(source,syntax.p,content,value.length,indents);
  indents.sort((a,b)=>a[0]-b[0]);
  // Each line break is a run of its own.
  function literal(to){
    while(last<to){
      while(indents[next]?.[1]<=last)next++;
      if(indents[next]?.[0]<=last){last=Math.min(indents[next][1],to);continue}
      const lf=source.indexOf('\n',last),b=lf===last?last+1:lf<0?to:Math.min(lf,to);
      runs.push([last,b,source.slice(last,b),'']);
      last=b;
    }
  }
  for(const p of pieces){
    const [a,b]=p;
    if(a<last||b<a||b>source.length)return plain();
    literal(a);
    if(p[2])runs.push(p);
    last=b;
  }
  literal(source.length);
  if(!runs.length&&!indents.length)return plain();
  field._lines=lines;
  field._pairs=pairs;field._indents=indents;return runs;
}
const lineKinds=['body','h','bullet','ordered','task','rule','fence','code','footnote','table','embed','image','video'];
const isItem=([,,kind])=>kind>1&&kind<5;
// Cover the source with whole lines, one entry for each paragraph and for each blank line between
// two. The entry of an item also has its level and the offset where its text starts. The bars of a
// quoted line without text stand for its markers, which `hidden` gets with the start of the last one.
function editorLines(source,paragraphs,content,limit,hidden){
  const lines=[];
  let at=0;
  function blank(to){
    while(at<to){
      const from=at;
      at=source.indexOf('\n',at)+1||source.length+1;
      const [marks]=from<limit&&source.slice(from,at).match(/^ {0,3}>(?: {0,4}>)*[ \t]*(?=\r?\n?$)/)||[];
      if(marks)hidden.push([from,from+marks.length,from+marks.replace(/ *>[ \t]*$/,'').length]);
      lines.push(marks?[at,'body',marks.split('>').length-1]:[at]);
    }
  }
  for(const [i,p] of paragraphs.entries()){
    const [a,b,kind,level,depth,quote]=p;
    blank(a);
    at=source.indexOf('\n',b)+1||source.length+1;
    lines.push([at,kind===4&&level?'done':lineKinds[kind]+(kind===1?level:''),quote,...isItem(p)?[depth+1,content[i]]:[]]);
  }
  blank(source.length+1);
  return lines;
}
/*}else{*//*}read*/// One source value and a pair of UTF-16 offsets outlive each DOM projection.
function styledEditor(){
  const n=document.createElement('div');
  n.setAttribute('contenteditable','plaintext-only');
  if(n.contentEditable!=='plaintext-only'/*read{*/||!globalThis.WebAssembly/*}else{*//*}read*/)return document.createElement('textarea');
  n.setAttribute('role','textbox');n.setAttribute('aria-multiline','true');
  let value='',runs=[],start=0,end=0,back=false,last,focused,identity,composing,before,typing,queued=false;
  // The lines that `n` shows, or null when its children are something else, and the elements of
  // those that the browser has edited since they were drawn.
  let drawn=null;
  const edited=new Set();
  const edits=new MutationObserver(noteEdits);
  edits.observe(n,{childList:true,characterData:true,subtree:true});
  function noteEdits(records){
    for(let {target} of records){
      if(target===n)drawn=null;
      while(target&&target.parentNode!==n)target=target.parentNode;
      edited.add(target);
    }
  }
  const undo=[],redo=[];
  function forget(){undo.length=redo.length=0;before=typing=null}
  function closed(){return !n.isConnected||n._retired||n.readOnly||n.disabled}
  function range(a,b){
    const r=document.createRange();
    function point(offset){
/*fonts{*/      // Many ranges can stand in a long text.
      let first=0;
      for(let to=runs.length;first<to;){const at=first+to>>1;if(runs[at][1]<offset)first=at+1;else to=at}
/*}else{*//*}fonts*/      for(const [i,j,text,,node] of runs/*fonts{*/.slice(first)/*}else{*//*}fonts*/){
        if(n._lines&&offset===j&&text.endsWith('\n'))continue;
        if(offset<=j&&node.hidden)return [node.parentNode,0];
        // The gap after a marker belongs before the caret.
        const mark=n._lines&&offset===j&&!node.nextSibling&&node.closest('[data-exact-marker]');
        if(mark){
          if(mark.nextSibling.nodeName==='BR')return [mark.parentNode,1];
          continue;
        }
/*atoms{*/        if(node._token&&offset<=j)return [node.parentNode,Array.prototype.indexOf.call(node.parentNode.childNodes,node)+(offset>i?1:0)];
/*}else{*//*}atoms*/        if(offset<=j)return [node.firstChild,offset<=i?0:offset===j?text.length:Math.min(offset-i,text.length)];
      }
      if(n._lines&&!n.lastChild.textContent)return [n.lastChild,0];
      const text=runs.at(-1)?.[4].firstChild;
      return text?[text,text.length]:[n,0];
    }
    r.setStart(...point(a));r.setEnd(...point(b));return r;
  }
  function snapshot(){return [value,start,end,back]}
  function restore(){
    if(document.activeElement!==n||composing)return;
    const r=range(start,end),s=document.getSelection();
    if(!s)return;
    const a=[r.startContainer,r.startOffset],b=[r.endContainer,r.endOffset];
    const points=()=>[s.anchorNode,s.anchorOffset,s.focusNode,s.focusOffset];
    const to=back?[...b,...a]:[...a,...b];
    last=points();
    if(to.every((v,i)=>v===last[i]))return;
    s.setBaseAndExtent(...to);
    last=points();
  }
  function notify(){
    if(queued)return;
    queued=true;
    // A microtask between native input listeners would report the old model.
    setTimeout(()=>{
      queued=false;
      if(document.activeElement===n&&!composing)n.dispatchEvent(new Event('selectionchange'));
    });
  }
  function sourceAt(pos,right){
    for(const [i,j,text/*atoms{*/,,,kind/*}else{*//*}atoms*/] of runs){/*atoms{*/
      if(kind&&pos>0&&pos<text.length)return right?i:j;/*}else{*//*}atoms*/
      if(pos<text.length||pos===text.length&&!right){
        if(pos===0)return i;
        if(text.length!==j-i)return j;
        return i+pos;
      }
      pos-=text.length;
    }
    return value.length;
  }
  function shownBefore(node,k){
    const prefix=document.createRange();prefix.setStart(n,0);prefix.setEnd(node,k);
    return prefix.toString().length;
  }
  function visibleAt(offset){
    let pos=0;
    for(const [i,j,text] of runs){
      if(offset<=i)break;
      pos+=offset<j?Math.min(offset-i,text.length):text.length;
    }
    return pos;
  }
  function offsetAt(node,k,right){
    if(node===n&&(k===0||k===n.childNodes.length))return k?value.length:0;
    return sourceAt(shownBefore(node,k),node.nodeType===3?k===0:right);
  }
  function read(){
    if(document.activeElement!==n||composing)return;
    const s=document.getSelection(),points=s&&[s.anchorNode,s.anchorOffset,s.focusNode,s.focusOffset];
    if(!s?.rangeCount||!n.contains(s.anchorNode)||!n.contains(s.focusNode)||last?.every((v,i)=>v===points[i]))return;
    last=points;
    const r=s.getRangeAt(0);
    start=offsetAt(r.startContainer,r.startOffset,true);
    end=r.collapsed?start:offsetAt(r.endContainer,r.endOffset,false);
    back=!r.collapsed&&(s.anchorNode!==r.startContainer||s.anchorOffset!==r.startOffset);
    notify();
  }
/*atoms{*/  function normalizeTokens(){
    for(const [i,j,,,,kind] of runs){
      if(!kind)continue;
      if(i<start&&start<j)start=start===end?j:i;
      if(i<end&&end<j)end=j;
    }
  }
/*}else{*//*}atoms*/  function draw(){
    runs=/*fonts{*/n.hasAttribute('data-exact-fonts')?decoratedRuns(n):/*}else{*//*}fonts*//*atoms{*/n._atoms?tokenRuns(n):/*}else{*//*}atoms*//*read{*/editorRuns(n);/*}else{*/[];/*}read*//*atoms{*/
    if(n._atoms)normalizeTokens();/*}else{*//*}atoms*/
    noteEdits(edits.takeRecords());
    if(n._lines)drawLines();
    else{
      const nodes=runs.map(drawRun);
      if(value.endsWith('\n'))nodes.push(document.createElement('br'));
      n.replaceChildren(...nodes);
      drawn=null;
    }
    edits.takeRecords();edited.clear();
    restore();notify();
  }
  function drawRun(run){
    const span=document.createElement('span');
    span.style.cssText=run[3];
    span.append(document.createTextNode(run[2]));
/*atoms{*/    if(run[5])drawAtom(span,run);
/*}else{*//*}atoms*/    return run[4]=span;
  }
  // Replace only the lines between the first and the last that look different. A line is compared
  // as it is drawn, so a line that changes its look because of another one is replaced too.
  function drawLines(){
    let k=0;
    const lines=n._lines.map(([end,kind,quote,level,text])=>{
      const from=k;
      let marks=0;
      for(;runs[k]?.[0]<end;k++)if(level&&runs[k][0]<text)marks++;
      return {look:[kind,quote,level,marks],runs:runs.slice(from,k)};
    });
    const old=drawn??[],most=Math.min(old.length,lines.length);
    let head=0,tail=0;
    while(head<most&&keepLine(old[head],lines[head]))head++;
    while(tail<most-head&&keepLine(old.at(-1-tail),lines.at(-1-tail)))tail++;
    const fresh=lines.slice(head,lines.length-tail).map(drawLine);
    if(head+tail){
      for(const line of old.slice(head,old.length-tail))line.block.remove();
      if(tail)lines.at(-tail).block.before(...fresh);
      else n.append(...fresh);
    }else n.replaceChildren(...fresh);
    drawn=lines;
  }
  // Give the line the elements of the one it repeats.
  function keepLine(old,line){
    if(edited.has(old.block)||old.runs.length!==line.runs.length||old.look.some((v,i)=>v!==line.look[i])||
       old.runs.some((run,i)=>run[2]!==line.runs[i][2]||run[3]!==line.runs[i][3]/*atoms{*/||!sameAtom(run,line.runs[i])/*}else{*//*}atoms*/))return false;
    line.block=old.block;
    for(const [i,run] of line.runs.entries()){
      run[4]=old.runs[i][4];/*atoms{*/
      if(run[5])placeAtom(run[4],run);/*}else{*//*}atoms*/
    }
    return true;
  }
  function drawLine(line){
    const {look:[kind,quote,level,marks],runs}=line;
    const block=line.block=document.createElement('div');
    if(kind)block.setAttribute('data-exact-line',kind);
    for(const [name,value] of [['quote',quote],['level',level]])if(value){
      block.setAttribute('data-exact-'+name,value);
      block.style.setProperty('--exact-'+name,value);
    }
    let mark=null;
    if(marks){
      mark=document.createElement('span');
      mark.setAttribute('data-exact-marker','');
      mark.append(...runs.slice(0,marks).map(drawRun));
      block.append(mark);
    }
    for(const run of runs.slice(marks)){
      const node=drawRun(run);
      // A caret cannot always enter a line that has only its line break.
      if(block.lastChild===mark&&run[2]==='\n'){
        block.append(document.createElement('br'));
        node.hidden=true;
      }
      block.append(node);
    }
    if(block.lastChild===mark)block.append(document.createElement('br'));
    return block;
  }
  function input(type,data=null){
    n.dispatchEvent(new InputEvent('input',{bubbles:true,inputType:type,data/*task{*/,isComposing:!!composing/*}else{*//*}task*/}));/*fonts{*/
    reveal();/*}else{*//*}fonts*/
  }
/*fonts{*/  // A browser scrolls the field to the caret only for an edit of its own.
  function reveal(){
    if(!n._lines||document.activeElement!==n)return;
    const at=back?start:end,caret=range(at,at),{startContainer:node}=caret,box=n.getBoundingClientRect();
    // A line without text gives its caret no rectangle.
    const rect=caret.getClientRects()[0]??(node.closest?node:node.parentNode).getBoundingClientRect();
    for(const [from,to,edge,size,scroll] of [['top','bottom','clientTop','clientHeight','scrollTop'],['left','right','clientLeft','clientWidth','scrollLeft']]){
      const first=box[from]+n[edge],last=first+n[size];
      if(rect[from]<first)n[scroll]-=first-rect[from];
      else if(rect[to]>last&&rect[to]-rect[from]<n[size])n[scroll]+=rect[to]-last;
    }
  }
/*}else{*//*}fonts*/  // A saved draft may already exceed the limit. Let each edit shorten it.
  function overLimit(text){
    const max=n.maxLength;
    return max>=0&&text.length>max&&text.length>=value.length;
  }
  function write(text,a,b,type,data,prior=snapshot()/*task{*/,box/*}else{*//*}task*/){
    if(closed()||/*fonts{*/type&&/*}else{*//*}fonts*/overLimit(text))return false;
    const now=performance.now(),simple=type==='insertText'&&data?.length===1;
    if(!simple||!typing||prior[1]!==prior[2]||typing.pos!==prior[1]||now-typing.at>1000){
      undo.push(prior);
      let size=undo.reduce((sum,[s])=>sum+s.length,0);
      while(undo.length>1&&(undo.length>100||size>524288))size-=undo.shift()[0].length;
    }
    typing=simple?{pos:b,at:now}:null;
    redo.length=0;
    value=text;start=a;end=b;back=false;
    /*task{*/if(!box)/*}else{*//*}task*/draw();return true;
  }
  // Expand deletions of complete labels to include their hidden syntax.
  // For partial labels crossing a boundary keep the surviving opener or closer.
  function replace(a,b,data){
    const {text,caret}=cut(a,b,data);
    return [text,caret,caret];
  }
  // `from` and `to` are the ends of the expanded range, and `part` is its text without the
  // delimiters that survive.
  function cut(a,b,data){
    const kept=[];
    let close='',open='';
    for(const [i,j,k,l] of n._pairs??[]){
      if(a<=j&&b>=k&&(!data||a<j||b>k)){
        a=Math.min(a,i);b=Math.max(b,l);
      }else if(j<a&&a<=k&&l<=b){
        close+=value.slice(k,l);kept.push([k,l]);
      }else if(a<=i&&j<=b&&b<k){
        open=value.slice(i,j)+open;kept.push([i,j]);
      }
    }
    let part='',at=a;
    for(const [i,j] of kept.sort((x,y)=>x[0]-y[0])){part+=value.slice(at,i);at=j}
    part+=value.slice(at,b);
    return {text:value.slice(0,a)+close+data+open+value.slice(b),caret:a+close.length+data.length,from:a,to:b,part};
  }
  function splice(a,b,data,type,prior){
    return write(...replace(a,b,data),type,data,prior);
  }
  // Put `text` at an offset, or move the selection of `prior` there with its hidden syntax. A move
  // is one edit, so a refused one leaves the text where it was.
  function dropAt(at,text,prior){
    let rest=value;
    if(prior){
      const [,a,b]=prior,moved=cut(a,b,'');
      if(at>=moved.from&&at<=moved.to)return;
      ({text:rest,part:text}=moved);
      if(at>moved.to)at-=value.length-rest.length;
    }
    if(write(rest.slice(0,at)+text+rest.slice(at),at,at+text.length,'insertFromDrop',text,prior))input('insertFromDrop',text);
  }
  // Replace a range of the visible text. All of it stands for the whole source.
  function edit(a,b,size,data,type,prior){
    const all=a===0&&b===size;
    let left=all?0:sourceAt(a,true);
    // The start of an item's line is before the spaces that its level replaces.
    if(/LineBackward$/.test(type))left=n._indents?.find(([,j])=>j===left)?.[0]??left;
    return splice(left,all?value.length:b===a?left:sourceAt(b,false),data,type,prior);
  }
/*beforeinput{*/  // An edit that the editor makes itself has no event of the browser before it.
  function propose(type,data=null){
    if(closed())return false;
    const kept=n.dispatchEvent(new InputEvent('beforeinput',{bubbles:true,cancelable:true,inputType:type,data}));
    before=null;return kept;
  }
/*}else{*//*}beforeinput*/  function insert(data,type){
/*beforeinput{*/    if(type==='insertFromPaste'&&!propose(type,data))return;
/*}else{*//*}beforeinput*/    read();
    if(splice(start,end,data,type))input(type,data);
  }
/*task{*/  // The box of a task under the pointer, or beside it before the words of its first line.
  function boxAt(e){
    const line=e.target.closest('[data-exact-line=task],[data-exact-line=done]');
    const run=line&&runs.find(([,,text,,node])=>/^[☐☑]$/.test(text)&&line.contains(node)&&
      // A composition can replace the sign.
      node.lastChild?.data?.includes(text));
    if(!run||closed())return;
    const marker=run[4].parentNode;
    // Words of a second row can stand below the box.
    if(e.target!==line&&!marker.contains(e.target))return;
    const mark=marker.getBoundingClientRect(),{top}=line.getBoundingClientRect();
    const {direction,paddingTop}=getComputedStyle(line),first=top+line.clientTop+parseFloat(paddingTop);
    // As tall as the first line, and at least 24px where the item is.
    if(e.clientY<Math.max(top+24,mark.top+mark.bottom-first)&&
      (direction==='rtl'?e.clientX>mark.left:e.clientX<mark.right))return run;
  }
  // The source keeps its length, so the box alone is drawn anew. The caret, a selection and a
  // composition stay in their nodes.
  function tick(run){
    read();
    const type='insertReplacementText',at=run[0]+1,data=run[2]==='☐'?'x':' ';
/*beforeinput{*/    // The action can replace the value or lock the field.
    if(!propose(type,data)||!runs.includes(run))return;
/*}else{*//*}beforeinput*/    const text=value.slice(0,at)+data+value.slice(at+1),prior=snapshot();
    if(!write(text,start,end,type,data,prior,true))return;
    back=prior[3];
    // A word composed at the start of the line stands before the sign in the same node.
    const node=run[4].lastChild,sign=data==='x'?'☑':'☐';
    node.replaceData(node.data.lastIndexOf(run[2]),1,sign);
    run[2]=sign;
    run[4].closest('[data-exact-line]').setAttribute('data-exact-line',data==='x'?'done':'task');
    if(composing){
      composing[0]=text;
      if(composing.pending)composing.pending=replace(composing[1],composing[2],composing.data??'');
    }
    // Without the focus no blur follows to report the change. The action can move the focus.
    const away=document.activeElement!==n;
    restore();notify();input(type,data);
    if(away&&value!==prior[0])n.dispatchEvent(new Event('change',{bubbles:true}));
  }
/*}else{*//*}task*/  function history(reverse){
    if(closed()||composing)return;
    const state=(reverse?undo:redo).pop();
    if(!state)return;
    read();(reverse?redo:undo).push(snapshot());
    typing=null;[value,start,end,back]=state;
    draw();input(reverse?'historyUndo':'historyRedo');
  }
  n._styled={
    sync(){
      const on=!n.disabled&&!n.readOnly;
      const mode=on?'plaintext-only':'false';
      if(identity!==n.id||n.disabled)forget();
      identity=n.id;
      if(n.contentEditable!==mode)n.contentEditable=mode;
      n.ariaPlaceholder=n.getAttribute('placeholder');
      n.ariaReadOnly=String(n.readOnly);n.ariaDisabled=String(n.disabled);
    },
    refresh(){if(!composing){read();draw()}},
/*fonts{*/    // Draw the letters that the decorations give the text now. True while a composition owns them.
    follow(){
      if(composing)return true;
      const next=decoratedRuns(n);
      if(next.length!==runs.length||next.some(([,j,,css],k)=>j!==runs[k][1]||css!==runs[k][3])){read();draw()}
    },
/*}else{*//*}fonts*//*press{*/    get composing(){return !!composing},
/*}else{*//*}press*//*upgrade{*/    rewrite(text,a,b){
      typing=before=null;
      value=text;start=a;end=b;
      if(a===b)back=false;
      draw();
    },
/*}else{*//*}upgrade*/    replace(text,a,b){
      if(overLimit(text))return;
      n.focus({preventScroll:true});
      if(document.activeElement!==n)return;
      read();
      if(write(text,a,b,'insertReplacementText'))input('insertReplacementText');
    },
    read
  };
  Object.defineProperties(n,{
    value:{get:()=>composing?.pending?.[0]??value,set(text){
      if(text===value)return;
      value=String(text);forget();
      start=end=value.length;back=false;draw();
    }},
    defaultValue:{get:()=>n._default??'',set(text){n.value=n._default=text}},
    selectionStart:{get(){read();return composing?.pending?.[1]??start}},
    selectionEnd:{get(){read();return composing?.pending?.[2]??end}},
    selectionDirection:{get(){read();return back?'backward':'forward'}},
    maxLength:{get:()=>Number(n.getAttribute('maxlength')??-1)},
    readOnly:{get:()=>n.hasAttribute('readonly')},
    disabled:{get:()=>n.hasAttribute('disabled')}
  });
  n.createValueRange=range;
/*fonts{*/  // The limit is for the person, as in a `textarea`.
  n.setRangeText=(text,...rest)=>{
    const next=document.createElement('textarea');
    read();next.value=value;next.setSelectionRange(start,end);next.setRangeText(text,...rest);
    write(next.value,next.selectionStart,next.selectionEnd);
  };
/*}else{*//*}fonts*/  n.setSelectionRange=(a,b,dir)=>{
    end=Math.max(0,Math.min(b,value.length));start=Math.max(0,Math.min(a,end));back=dir==='backward';
/*atoms{*/    if(n._atoms)normalizeTokens();
/*}else{*//*}atoms*/    restore();notify();
  };
  n.select=()=>{n.focus();n.setSelectionRange(0,value.length)};
  n.addEventListener('focus',()=>{focused=value;restore();notify()});
  n.addEventListener('blur',()=>{
    typing=null;
    if(!document.hidden)finishComposition(composing?.data);
    if(focused!==value)n.dispatchEvent(new Event('change',{bubbles:true}));
  });
  n.addEventListener('keydown',e=>{
    if(e.defaultPrevented||composing||e.isComposing||e.altKey||e.ctrlKey===e.metaKey)return;
    const k=e.key.toLowerCase();
    if(k==='a'){e.preventDefault();n.select()}
    if(k==='z'||k==='y'){e.preventDefault();/*beforeinput{*/propose(k==='z'&&!e.shiftKey?'historyUndo':'historyRedo')/*}else{*/history(k==='z'&&!e.shiftKey)/*}beforeinput*/}
  });
/*copy{*/  for(const type of ['copy','cut'])n.addEventListener(type,e=>{
    if(!n._atoms/*fonts{*/&&!n.hasAttribute('data-exact-fonts')/*}else{*//*}fonts*/||e.defaultPrevented||!e.clipboardData||composing)return;
    read();
    if(start===end)return;
    e.preventDefault();
    e.clipboardData.setData('text/plain',value.slice(start,end));
    if(type==='cut'&&/*beforeinput{*/propose('deleteByCut')&&/*}else{*//*}beforeinput*/splice(start,end,'','deleteByCut'))input('deleteByCut');
  });
/*}else{*//*}copy*//*task{*/  let pressed,touch;
  // In a focused field iOS moves the caret for a tap whatever becomes of its mousedown.
  n.addEventListener('touchstart',e=>{
    touch=document.activeElement===n&&e.cancelable&&!e.defaultPrevented&&!e.touches[1]&&boxAt(e.touches[0])&&e.touches[0];
    if(touch)e.preventDefault();
  },{passive:false});
  n.addEventListener('touchend',e=>{
    const [{target,clientX,clientY}]=e.changedTouches;
    // A swipe is no press.
    pressed=touch&&Math.hypot(clientX-touch.clientX,clientY-touch.clientY)<10;
    touch=null;
    // No click follows a canceled touch.
    if(pressed)target.dispatchEvent(new MouseEvent('click',{bubbles:true,cancelable:true,detail:1,clientX,clientY}));
  });
  n.addEventListener('mousedown',e=>{
    pressed=!e.button&&!e.defaultPrevented&&boxAt(e);
    // The focus and the caret stay where they are.
    if(pressed)e.preventDefault();
  });
  n.addEventListener('click',e=>{
    // A click without a pointer has no detail and no place.
    const run=pressed&&e.detail&&boxAt(e);
    pressed=null;
    if(run)tick(run);
  });
/*}else{*//*}task*/  n.addEventListener('paste',e=>{
    if(e.defaultPrevented||composing||!e.clipboardData)return;
    e.preventDefault();insert(e.clipboardData.getData('text/plain').replace(/\r\n?/g,'\n'),'insertFromPaste');
  });
  // The browser deletes dragged text before it inserts it. In a drop on this field the deletion
  // waits for the insertion, because it would replace the elements at the drop.
  let drop=null;
  n.addEventListener('dragstart',()=>{drop=null});
  n.addEventListener('drop',()=>{drop={}});
  n.addEventListener('beforeinput',e=>{
    if(e.defaultPrevented||composing||e.isComposing)return;
    read();before=snapshot();
    if(!e.cancelable)return;
    if(e.inputType==='deleteByDrag'&&drop){
      e.preventDefault();
      if(start<end)drop.prior=before;
      return;
    }
    if(e.inputType==='insertFromDrop'){
      const prior=drop?.prior,[to]=e.getTargetRanges();
      const text=e.dataTransfer?.getData('text/plain').replace(/\r\n?/g,'\n');
      drop=null;
      if(!prior&&!text)return;
      e.preventDefault();
      n.focus({preventScroll:true});
      dropAt(to?offsetAt(to.startContainer,to.startOffset,true):start,text,prior);
      return;
    }/*fonts{*/
    if(n.hasAttribute('data-exact-fonts')&&(e.inputType==='insertParagraph'||e.inputType==='insertLineBreak')){
      e.preventDefault();insert('\n',e.inputType);return;
    }/*}else{*//*}fonts*//*atoms{*/
    if(n._atoms){
      if(n._atoms.plain&&(e.inputType==='insertParagraph'||e.inputType==='insertLineBreak')){
        e.preventDefault();insert('\n',e.inputType);return;
      }
      const back=e.inputType==='deleteContentBackward';
      if(back||e.inputType==='deleteContentForward'){
        const token=runs.find(([a,b,,,,kind])=>kind&&(back?b===start:a===end));
        if(start!==end||token){
          e.preventDefault();
          const [a,b]=start===end?token:[start,end];
          if(splice(a,b,'',e.inputType))input(e.inputType);
          return;
        }
      }
    }/*}else{*//*}atoms*/
    if(n._lines&&e.inputType.startsWith('delete')){
      // Each line is an element, and browsers join elements in ways of their own.
      const shown=runs.map(p=>p[2]).join('');
      const back=e.inputType.endsWith('Backward'),ahead=e.inputType.endsWith('Forward'),near=e.getTargetRanges()[0];
      let a=visibleAt(start),b=visibleAt(end),done;
      if(a===b){
        // The indentation of an item goes before its line joins another, one character at a time
        // unless a word or the line is deleted. A quoted line without text loses one marker.
        const indent=back&&n._indents.find(([i,j])=>i<start&&start<=j);
        if(indent)done=splice(e.inputType==='deleteContentBackward'?indent[2]??start-1:indent[0],start,'',e.inputType);
        else if((back||ahead)&&shown[back?a-1:b]==='\n'){
          back?a--:b++;
          // A quoted line without text leaves with its markers.
          const from=sourceAt(a,true),to=sourceAt(b,false);
          const mark=n._indents.find(([i,j,last])=>last!==undefined&&(j===from||i===to));
          if(mark)done=splice(Math.min(from,mark[0]),Math.max(to,mark[1]),'',e.inputType);
        }else if(near&&!near.collapsed){
          // Firefox also removes the line break after a space that ends its line.
          const from=ahead?a:shownBefore(near.startContainer,near.startOffset);
          let to=back?b:shownBefore(near.endContainer,near.endOffset);
          if(!back&&shown[to-1]==='\n')to--;
          if(!back&&!ahead||shown[to]==='\n')[a,b]=[from,to];
        }
        // Without a direction there is nothing beside the caret to delete.
        if(!back&&!ahead&&a>=b)return e.preventDefault();
      }
      // A browser that did not clear the field itself can refuse the next key.
      if(done!==undefined||a<b&&b-a<shown.length){
        e.preventDefault();
        if(done??edit(a,b,shown.length,'',e.inputType))input(e.inputType);
        return;
      }
    }
    if(e.inputType==='historyRedo'||e.inputType==='historyUndo'){
      e.preventDefault();history(e.inputType==='historyUndo');
    }else if(e.inputType==='insertText'&&e.data!=null){
      e.preventDefault();insert(e.data,e.inputType);
    }
  });
  n.addEventListener('compositionstart',()=>{read();composing=snapshot()});
  function finishComposition(data){
    if(!composing)return;
    const prior=composing;composing=null;
    if(!data||value!==prior[0]||!splice(prior[1],prior[2],data,'insertCompositionText',prior))draw();
  }
  n.addEventListener('compositionend',e=>finishComposition(e.data));
  // Native deletion, dictation and autocorrect may arrive without a
  // cancelable beforeinput. Map only the changed visible text to source.
  n.addEventListener('input',e=>{
    if(composing){
/*task{*/      // A press on a box does not end the composition.
      if(!e.isTrusted&&e.inputType==='insertReplacementText')return;
/*}else{*//*}task*/      if(e.isComposing){
        composing.data=e.data;
        composing.pending=replace(composing[1],composing[2],e.data??'');
        return;
      }
      // Missing compositionend. Hear the browser's final DOM edit once.
      before=composing;composing=null;
    }else if(!e.isTrusted)return;
    const visible=runs.map(p=>p[2]).join(''),next=n.textContent;
    const prior=before??snapshot();before=null;
    if(visible===next)return;
    let a=0,b=visible.length,c=next.length;
    const sel=document.getSelection();
    let limit=c;
    if(sel?.rangeCount&&n.contains(sel.focusNode)){
      const after=sel.getRangeAt(0).cloneRange();after.setStart(n,0);
      limit=after.toString().length;
    }
    while(a<b&&a<c&&a<limit&&visible[a]===next[a])a++;
    while(b>a&&c>a&&visible[b-1]===next[c-1]){b--;c--}
    if(!edit(a,b,visible.length,next.slice(a,c),e.inputType,prior))draw();
  },true);
  return n;
}
document.addEventListener('selectionchange',()=>document.activeElement?._styled?.read());
