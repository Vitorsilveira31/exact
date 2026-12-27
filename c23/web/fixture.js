// Read document metadata from the active branch, including per-item overrides.
export function content(ex,read) {
  const heads = Array.from({length:ex.ex_count()},(_,i)=>i).filter(i=>read(ex.ex_tag(i))==='head');
  const initialTitle=document.title;
  const description=document.createElement('meta');
  description.name='description';
  let location;
  function update() {
    let title=initialTitle, summary='';
    for (const i of heads) {
      if (!ex.ex_visible(i)) continue;
      for (let j=0;j<ex.ex_style_count(i);j++) {
        const name=read(ex.ex_style_key(i,j)), value=read(ex.ex_style_value(i,j));
        if (name==='title') title=value;
        if (name==='description') summary=value;
      }
    }
    if (document.title!==title) document.title=title;
    if (summary) {
      if (description.content!==summary) description.content=summary;
      if (!description.isConnected) document.head.append(description);
    } else description.remove();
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
