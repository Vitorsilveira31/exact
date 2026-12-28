import {transitionCss} from './springs.js';

export function clickNode(ex,i,event) {
  if (!ex.ex_web_click) return ex.ex_press(i);
  const mods=event.shiftKey | event.ctrlKey<<1 | event.altKey<<2 | event.metaKey<<3 | (event.isTrusted===false)<<4;
  return ex.ex_web_click(i,event.detail,mods);
}

// The same projection produces a static document at build time or updates a
// live DOM. The C model owns the tree, bindings, navigation and event state.
export function binding(ex) {
  const memory = new Uint8Array(ex.memory.buffer);
  const decoder = new TextDecoder('utf-8',{ignoreBOM:true});
  const read = (ptr,size) => decoder.decode(memory.subarray(ptr,
    size===undefined ? memory.indexOf(0,ptr) : ptr+size));
  const encoder = new TextEncoder();
  function write(value, offset=0, limit=1024) {
    const bytes = encoder.encode(value);
    if (offset + bytes.length >= limit || bytes.includes(0)) return 0;
    const dst = ex.ex_buffer() + offset;
    memory.set(bytes, dst);
    memory[dst + bytes.length] = 0;
    return dst;
  }
  return { read, write };
}

// Expand before diffing DOM styles. Reapplying a changed shorthand must
// preserve the explicit longhand on its other side. Contract also accepts
// unitless numbers as pixels in an inline pair, e.g. "8 16".
function inlineSpacing(style,key,value) {
  const text=value.trim();
  let split=0,depth=0;
  for (;split<text.length;++split) {
    const c=text[split];
    if (c==='(') ++depth;
    else if (c===')') --depth;
    else if (!depth && /\s/.test(c)) break;
  }
  const side=s=>s && Number.isFinite(+s)?s+'px':s;
  style[key+'-start']=side(text.slice(0,split));
  style[key+'-end']=side(text.slice(split).trim() || text);
}

export function describe(ex, read, i, roles) {
  const kind = ex.ex_kind(i), tag = read(ex.ex_tag(i)), role = read(ex.ex_role(i));
  const svg = ex.ex_svg(i), heading = ex.ex_heading(i);
  let parent = ex.ex_parent(i), parentTag = parent >= 0 ? read(ex.ex_tag(parent)) : '';
  // A projected range is a comment in its owner's box.
  if (parentTag==='range') {
    parent=ex.ex_parent(parent);
    parentTag=read(ex.ex_tag(parent));
  }
  const inline = ['paragraph','strong','em'].includes(parentTag);
  const surface = tag==='remote-surface' || tag==='widget-surface';
  let name = surface ? 'exact-slot' : svg ? tag : heading ? 'h'+heading : tag === 'link' ? 'a' :
    tag === 'item-entry' || tag.startsWith('guide-') ? 'div' :
    tag === 'image' ? ((read(ex.ex_icon(i)) || read(ex.ex_text(i))).startsWith('symbol:') ? 'svg' : 'img') :
    ['main','dialog','header','footer','section','hr','progress','strong','em','canvas','details','summary',
      'nav','article','aside','table','caption','thead','tbody','tr','th','td','textarea','audio','video',
      'fieldset','legend','label','select','datalist','option','optgroup','dl','dt','dd'].includes(tag) ? tag :
    kind === 3 ? 'button' : kind === 4 || kind === 5 ? 'input' : inline ? 'span' : 'div';
  const text = kind === 2 || kind === 3 ? read(ex.ex_text(i),ex.ex_text_length(i)) : '';
  const attrs = {}, style = {};
  if (parentTag==='summary' && kind===2) style.display='inline';
  if (typeof ANCHORS!=='undefined' && ANCHORS) {
    const row=read(ex.ex_row_key(i));
    if (row && (parent<0 || read(ex.ex_row_key(parent))!==row)) style['anchor-scope']='all';
  }
  if (tag==='hr') attrs['data-exact-layout']='r';
  if (tag==='dl') attrs['data-exact-layout']='d';
  let stops, viewport, markup, atoms, transfer, scrollTop, scrollLeft;
  const put = (key, value) => { if (value) attrs[key] = value; };
  const px = (key,value) => { if (value) style[key] = value+'px'; };
  const token = key => {
    for (let j=0; j<ex.ex_token_count(); ++j) {
      if (read(ex.ex_token_name(j)) !== key) continue;
      const day = read(ex.ex_token_value(i,j,0)), night = read(ex.ex_token_value(i,j,1));
      return day === night ? day : 'light-dark('+day+','+night+')';
    }
    return key;
  };
  put('id', read(ex.ex_dom_id(i)));
  put('data-testid', read(ex.ex_id(i)));
  if (surface) attrs['data-exact-surface']=tag.split('-')[0];
  put('role',role || (tag==='list' ? 'list' : ''));
  if ((role==='toolbar' || role==='grid') && !(ex.ex_event_mask(i)&65536))
    attrs['data-exact-arrows']='';
  if (role==='button' && name!=='button' && ex.ex_pressable(i)) {
    for (let ancestor=parent; ancestor>=0; ancestor=ex.ex_parent(ancestor)) {
      const group=read(ex.ex_role(ancestor));
      if (group!=='toolbar' && group!=='grid') continue;
      attrs['data-exact-press']='';
      attrs.tabindex='0';
      break;
    }
  }
  if (ex.ex_has_label(i)) attrs['aria-label'] = read(ex.ex_label(i));
  if (name === 'img') attrs.alt = read(ex.ex_label(i));
  put('aria-controls', read(ex.ex_controls(i)));
  if (role === 'radio' || role === 'checkbox' || kind===5) attrs['aria-checked'] = String(!!ex.ex_checked(i));
  if (role === 'tab') attrs['aria-selected'] = String(!!ex.ex_selected(i));
  if (name === 'a' && role === 'tab') style.color = 'inherit';
  if (ex.ex_pressed(i) >= 0) attrs['aria-pressed'] = ['false','true','mixed'][ex.ex_pressed(i)];
  if (ex.ex_disabled(i)) attrs.disabled = '';
  if (kind === 4) put('placeholder', read(ex.ex_placeholder(i)));
  if (ex.ex_radio(i)) put('name', read(ex.ex_name(i)));
  if (name==='option' || ex.ex_radio(i)) attrs.value = read(ex.ex_option(i));
  if (heading) {
    attrs['data-exact-layout'] = 'h';
    style['font-size'] = ([0,1.6875,1.3125,1.1875][heading] || 1)+'rem';
    style['font-weight'] = heading<=2 ? '700' : '600';
  }
  let bare = kind===3 && (role==='gridcell' || ex.ex_rich_button(i) || !!read(ex.ex_icon(i)) || !!(ex.ex_event_mask(i)&47));
  if (kind===3) {
    attrs.type = 'button';
    for (let j=0; j<ex.ex_style_count(i); ++j) {
      if (['reorderFor','scroll-snap-align'].includes(read(ex.ex_style_key(i,j)))) bare=true;
      if (read(ex.ex_style_key(i,j))==='display' && read(ex.ex_style_value(i,j))==='block') bare=true;
      if (read(ex.ex_style_key(i,j))==='appearance') bare = read(ex.ex_style_value(i,j))==='none';
      if (read(ex.ex_style_key(i,j))==='command' && read(ex.ex_style_value(i,j))==='request-close') bare = true;
    }
    if (bare) attrs['data-exact-layout'] = 'b';
  }
  if (!tag && kind <= 1) {
    style.display = 'flex';
    if (!kind) style['flex-direction'] = 'column';
  }
  // Only a lowered pressable drops browser chrome. A simple text button
  // retains the platform's native focus, colors and metrics.
  if (bare) Object.assign(style, {
    background:'none', border:'0', padding:'0', font:'inherit', color:'inherit', 'text-align':'center',
  });
  if (tag === 'scroll' || tag === 'list') style['overflow-y'] = 'auto';
  if (ex.ex_full_width(i)) style.width = '100%';
  if (ex.ex_full_height(i)) style.height = '100%';
  px('width', ex.ex_width(i));
  px('height', ex.ex_height(i));
  if (ex.ex_min_zero(i) & 1) style['min-width'] = '0';
  if (ex.ex_min_zero(i) & 2) style['min-height'] = '0';
  px('gap', ex.ex_gap(i));
  px('margin-top', ex.ex_margin_top(i));
  if (ex.ex_flex(i)) style.flex = ex.ex_flex(i);
  if (ex.ex_absolute(i)) { style.position = 'absolute'; if (ex.ex_inset(i)) style.inset = '0'; }
  else if (tag==='list' || ex.ex_relative(i) || (read(ex.ex_nav_back(i)) && !!read(ex.ex_nav_key(i)))) style.position = 'relative';
  const py = ex.ex_padding(i), x = ex.ex_padding_x(i);
  if (py || x) style.padding = py+'px '+x+'px';
  px('padding-top', ex.ex_padding_top(i));
  if (read(ex.ex_font(i)) === '-exact-body') style.font = '1rem system-ui,sans-serif';
  if (read(ex.ex_font(i)) === '-exact-caption1')
    Object.assign(style,{'font-size':'0.6875rem','font-style':'normal'});
  px('font-size', ex.ex_font_size(i));
  if (ex.ex_tabular(i)) style['font-variant-numeric'] = 'tabular-nums';
  const ink=value=>roles && Object.hasOwn(roles,value) ? roles[value] : value;
  const color=read(ex.ex_color(i));
  if (color) {
    const value=token(color);
    if (kind!==3 || bare || value!=='AccentColor') style.color=ink(value);
  }
  for (let j=0; j<ex.ex_style_count(i); ++j) {
    const key=read(ex.ex_style_key(i,j));
    const raw=read(ex.ex_style_value(i,j));
    if (key==='lang') { attrs.lang=raw; continue; }
    if (key==='interestfor') { attrs['data-exact-interestfor']=raw; continue; }
    let value=token(raw);
    if (roles && (key.endsWith('-color') || ['background','fill','stroke','color'].includes(key)))
      value=ink(value);
    if ((tag==='dd' || tag==='dl') && key.startsWith('margin-') && (!value || value==='unset'))
      value='revert-layer';
    if (key==='padding-inline' || key==='margin-inline') {
      inlineSpacing(style,key,value);
      continue;
    }
    if (key==='navigationSplit') {
      attrs['data-exact-split']=value;
      continue;
    }
    if (key==='-exact-tint-color') {
      // Exact symbols follow the computed ink. Inheriting the tint must
      // leave an explicit text color intact (web/src/styles.rs).
      if (value.toLowerCase()!=='currentcolor' && value!=='unset') style.color=value;
      continue;
    }
    if (key==='href' && inline && !svg) {
      // An inline run with an href is a link even when it also carries emphasis.
      // Use the browser URL rules from web/src/sanitize.rs before activating it.
      name='a';
      if (/\p{Cc}|^ *[/\\]{2}/u.test(value) ||
          (/^ *[^/?#\\:]*:/.test(value) && !/^ *(?:https?|mailto|tel):/i.test(value)))
        throw Error('href needs http, https, mailto, tel or a relative browser URL');
    }
    if (key==='href' && !value) continue;
    if (key==='route-cover') {
      attrs['data-route-pane']=attrs.inert='';
      continue;
    }
    if (svg && key==='background-color') {
      style[key]=value;
      continue;
    }
    if (name==='select' && key==='option-lines') continue;
    if (name==='optgroup' && key==='label') attrs.label=value;
    else if (svg || key.startsWith('aria-') || ['type','inputmode','autocomplete','autocapitalize','autocorrect','writingsuggestions',
      'list','rowspan','colspan','enterkeyhint','href','value','scope','alt','loading','fetchpriority','tabindex','maxlength','min','max','step',
      'title','spellcheck','closedby','popover','popovertarget','popovertargetaction','draggable'].includes(key)) attrs[key] = value;
    else if (name==='a' && (key==='target' || key==='rel')) attrs[key]=value;
    else if (name==='a' && key==='window') attrs['data-route-window']=value;
    else if (key==='open' && name==='details') {
      attrs['data-exact-open']=value;
      if (value==='true') attrs.open='';
    }
    else if (key==='retainFocus') { if (value==='true') attrs['data-exact-retain-focus']=''; }
    else if (key === 'contextPopover') attrs['data-context']=value;
    else if (key === 'dataTransfer') transfer=value;
    else if (key==='autofocus' || key==='inert') { if (value==='true') attrs[key]=''; }
    else if (key==='scrollTop') scrollTop=Number(value);
    else if (key==='scrollLeft') scrollLeft=Number(value);
    else if (key==='multiple' || key==='document') {
      if (value==='true') attrs[key==='document' ? 'data-exact-scroll-document' : key]='';
    }
    else if (tag==='video' && (typeof BUNDLED_VIDEO==='undefined' || BUNDLED_VIDEO) &&
             ['startTime','endTime','playbackVisibilityThreshold','currentTime','autoplay'].includes(key))
      attrs['data-'+key.toLowerCase()]=value;
    else if (tag==='video' && (typeof BUNDLED_VIDEO==='undefined' || BUNDLED_VIDEO) &&
             ['controls','playsinline','loop'].includes(key)) { if (value==='true') attrs[key]=''; }
    else if ((tag==='audio' || tag==='video') && ['paused','volume','muted','playbackRate','playback'].includes(key))
      attrs['data-'+key.toLowerCase()]=value;
    else if (key==='scrollFollowEnd') attrs['data-follow-end']=value;
    else if (key==='markup') markup = value;
    else if (typeof LINK_ATOMS!=='undefined' && LINK_ATOMS && key==='atoms') {
      atoms=value;
      style.position ||= 'relative';
    }
    else if (key==='max-width' && /^\d+$/.test(value)) style[key]=value+'px';
    else if (key === 'detents') stops = value;
    else if (key === 'viewport-fit') viewport = value;
    else if (key === 'navigationPresentation') attrs.navigationpresentation = value;
    else if (key === 'transformDragFor') attrs['data-transformdragfor']=value;
    else if (key === 'heightDragFor') attrs['data-exact-height-for']=value;
    else if (key === 'fieldDisabled') delete attrs.disabled;
    else if (key === '-exact-press-haptic') {
      attrs['data-exact-press-haptic']='';
      style['--exact-press-haptic']=value;
    }
    else if (key === 'gesture') attrs['data-exact-gesture'] = value;
    else if (key === 'code' && tag==='item-label') attrs.code = value;
    else if (key === 'token' && tag==='badge-preview') attrs.token = value;
    else if ((key==='feed'||key==='grid') && tag==='camera-preview') attrs[key] = value;
    else if (key === 'reorderGroup' || key === 'reorderFor') attrs['data-'+key.toLowerCase()] = value;
    else if (key === 'intersect-margin') attrs['data-exact-intersect-margin']=value;
    else if (key === 'listStyle') attrs['data-exact-list-style'] = value;
    else if (key==='src' && ['reference-page','check-page','article-pane'].includes(tag))
      attrs['data-source']=value;
    else if (tag==='live-video') attrs['data-'+key]=value;
    else if (tag==='canvas' && ['surface','work','name','material','station','focus','progress','now','em'].includes(key))
      attrs['data-'+key]=value;
    else if (key === 'readonly') { if (value==='true') attrs.readonly=''; }
    else if (key === 'border' && value.endsWith(' -exact-separator'))
      style.border=value.replace('-exact-separator','light-dark(#3c3c431f,#54545880)');
    else if (key === 'level' && name === 'canvas') attrs['aria-description'] = Math.round(Number(value)*100)+' percent';
    else if (key==='transition' || key==='-exact-layout-transition') {
      // Shell generation runs without browser bundle definitions.
      const css=typeof TRANSITION_ROWS==='undefined' || TRANSITION_ROWS ? transitionCss(value) : value;
      if (key==='transition') style.transition=css;
      else attrs['data-exact-move']=css===value ? value : 'spring:'+css;
    }
    else if (key === '-exact-exit-animation') attrs['data-exact-exit']=value;
    else if (key.startsWith('active-')) {
      attrs['data-exact-'+key]='';
      style['--exact-'+key]=value;
    }
    else if (key === 'placeholder-color') {
      if (value && value !== 'none') style['--exact-placeholder'] = value;
    } else if (key === 'line-clamp') {
      style.display = '-webkit-box';
      style['-webkit-box-orient'] = 'vertical';
      style['-webkit-line-clamp'] = value;
      style.overflow = 'hidden';
    } else if (key === 'destructive' && value === 'true') attrs['data-destructive'] = 'true';
    else if (key === 'border-radius' && kind===3 && !bare && value==='0px') continue;
    else if (!['commandfor','command','destructive','navigationBar','listStyle','keyboardDismissMode','surface','viewport-fit'].includes(key)) {
      if (['left','top','bottom','right'].includes(key)) delete style.inset;
      style[key] = value;
    }
  }
  if (name==='a') {
    if (attrs['data-route-window']) attrs.target='_blank';
    if (attrs.target?.toLowerCase()==='_blank' && !/(?:^|\s)noopener(?:$|\s)/i.test(attrs.rel||''))
      attrs.rel=attrs.rel ? attrs.rel+' noopener' : 'noopener';
  }
  // The default range track spans its container. The browser places
  // its native tick marks relative to that width, including end points.
  if (name==='input' && attrs.type==='range' && !style.flex && !style.width) style.width='100%';
  if ('disabled-opacity' in style) {
    if (ex.ex_disabled(i)) style.opacity=style['disabled-opacity'];
    delete style['disabled-opacity'];
  }
  if ((name==='fieldset' || name==='main') && style['flex-direction'] && !style.display) style.display='flex';
  // A literal link has the same line box as a link with a text child.
  const block=parentTag==='main' || parentTag==='section';
  if (name==='a' && kind===2 && block && !style.display) style.display='block';
  if (tag==='button-caption' || tag==='turning-caption') {
    style.display ||= 'flex';
    const column=style['flex-direction']==='column';
    const side=tag==='turning-caption' ? 'center' : style['text-align'] || 'center';
    style['justify-content'] ||= column ? 'center' : side;
    style['align-items'] ||= !column ? 'center' : side==='left' ? 'start' : side==='right' ? 'end' : side;
  }
  // Simple native captions use the browser's own centering when sized.
  // An unsized caption still uses flex in a row that cannot stretch it.
  if (name==='button' && !bare && !style.display && parent<0) style.display='block';
  if (name==='button' && !bare && !style.display && parent>=0) {
    const sized=style.width || style.height || style['min-width'] || style['min-height'] ||
      style.flex || style['flex-grow'] || style['flex-basis'] || style['aspect-ratio'];
    if (parentTag==='scroll') style.display='block';
    else if (block || parentTag==='view' || (parentTag==='box' && read(ex.ex_role(parent))==='gridcell')) {
      let grid=false;
      for (let j=0;j<ex.ex_style_count(parent);++j) {
        if (read(ex.ex_style_key(parent,j))==='display') grid=read(ex.ex_style_value(parent,j)).endsWith('grid');
      }
      const inset=style.left && style.right || style.top && style.bottom;
      style.display=sized || grid || inset ? 'block' : 'flex';
    }
    else if (!sized && tag!=='stretched-caption' && !parentTag && ex.ex_kind(parent)===1)
      style.display='flex';
  }
  if (markup==='markdown') style.position ||= 'relative';
  // Markdown editors always opt out of platform chrome (lower/src/fields.rs).
  if (name==='textarea' && markup==='markdown') style.appearance='none';
  if ('data-route-pane' in attrs)
    Object.assign(style,{visibility:'hidden',position:'fixed','inset-inline':'0','clip-path':'polygon(0 0)'});
  if (tag==='image' && name==='svg') {
    attrs.role ??= 'img';
    attrs['aria-label'] ??= attrs.alt || '';
    delete attrs.alt;
  }
  const node={ name, style, attrs, text, stops, viewport, markup, transfer, scrollTop, scrollLeft };
  if (typeof LINK_ATOMS!=='undefined' && LINK_ATOMS && atoms) node.atoms=atoms;
  return node;
}
