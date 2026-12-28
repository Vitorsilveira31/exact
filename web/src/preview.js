const origins = new Set(document.querySelector('script[data-preview-origins]').dataset.previewOrigins.split(' '));
const frames = new Map();
const selector = 'exact-preview[data-exact-preview]';

/*preview.document{*/// `local_document` in `preview.rs` says what this repairs.
function previewURL(source) {
  const [, base64, body] = /^data:text\/html(?:;charset=utf-8)?(;base64)?,([^]*)$/i.exec(source) ?? [];
  if (body === undefined) {
    const url = new URL(source);
    // URL parsing can strip whitespace from a malformed data header.
    return url.protocol === 'data:' ? null : url;
  }
  const html = base64 ? new TextDecoder('utf-8', {fatal:true}).decode(Uint8Array.from(atob(body), c => c.charCodeAt(0)))
    : decodeURIComponent(body.replace(/%(?![\da-f]{2})/gi, '%25')).replace(/^\ufeff/, '');
  const doctype = /^(?:[\t\n\f\r ]|<!--[^]*?-->)*<!doctype[^>]*>/i.exec(html)?.[0];
  return new URL('data:text/html;charset=utf-8,' + ((doctype ?? '<!doctype html>') +
    '<meta name="responsive-embedded-sizing" content="allow-origins=*">' + html.slice(doctype?.length ?? 0)).replace(/[%#\t\n\r]/g, encodeURIComponent));
}

/*}else{*//*}preview.document*/function unmount(host) {
  const frame = frames.get(host);
  if (!frame) return;
  frames.delete(host);
  frame.port?.close();
  frame.element.remove();
}

function update(host) {
  let source;
  try { source = /*preview.document{*/previewURL/*}else{*/new URL/*}preview.document*/(host.getAttribute('src')); } catch {}
  const sandbox = host.getAttribute('sandbox');
  const tokens = sandbox?.trim().split(/\s+/).filter(Boolean);
  const valid = tokens?.every(t => ['allow-scripts','allow-forms','allow-same-origin'].includes(t));
  const isolated = tokens?.includes('allow-same-origin');
  // CSP can upgrade an HTTP source to HTTPS. Use HTTP previews with an HTTP editor.
  const sharedOrigin = source?.origin === location.origin ||
    (source?.protocol === 'http:' && location.protocol !== 'http:');
  if (!source || source.username || source.password || /*preview.document{*/!(source.protocol === 'data:' ?
      !tokens?.length && (origins.has('data:') || host.dataset.exactPreview === 'data:') : origins.has(source.origin))/*}else{*/!origins.has(source.origin)/*}preview.document*/ ||
      !valid || (isolated && sharedOrigin)) {
    unmount(host);
    return;
  }
  const previous = frames.get(host);
  if (previous?.url === source.href && previous.sandbox === sandbox) {
    previous.element.title = host.title;
    return;
  }
  unmount(host);
  const root = host.shadowRoot ?? host.attachShadow({mode:'open'});
  const element = document.createElement('iframe');
  const frame = {url:source.href, authored:host.getAttribute('src'), sandbox, element, port:null};
  frames.set(host, frame);
  const current = () => host.isConnected && frames.get(host) === frame &&
    host.getAttribute('src') === frame.authored && host.getAttribute('sandbox') === sandbox;
  /*preview.part*/element.setAttribute('sandbox', sandbox);
  element.referrerPolicy = 'no-referrer';
  element.title = host.title;
  element.style.cssText = 'display:block;width:100%;height:100%;border:0';
  element.addEventListener('load', () => {
    if (!current()) return;
    frame.port?.close();
    if (isolated && element.sandbox.contains('allow-scripts')) {
      const channel = new MessageChannel();
      frame.port = channel.port1;/*preview.keep{*/
      // The page's script takes `_hears` as it attaches the action of this element, and leaves null.
      const kept = [], size = event => new TextEncoder().encode(event.data).length;
      let bytes = 0, dropped = 0;
      const keep = event => {
        kept.push(event);
        bytes += size(event);
        for (; kept.length > 32 || bytes > 65536; dropped++) bytes -= size(kept.shift());
      };
      // The microtask runs after the script has replayed `load`.
      if (host._hears !== null) host._hears = () => queueMicrotask(() => {
        /*preview.warn*/for (const event of kept) channel.port1.onmessage(event);
      });/*}else{*//*}preview.keep*/
      frame.port.onmessage = event => {
        if (frame.port === channel.port1 && current() && typeof event.data === 'string') {/*preview.keep{*/
          if (host._hears !== null) return keep(event);/*}else{*//*}preview.keep*/
          host.dispatchEvent(new MessageEvent('message', {data:event.data, origin:source.origin}));
        }
      };
      element.contentWindow.postMessage('exact-preview-connect', source.origin, [channel.port2]);
    }
    host.dispatchEvent(new Event('load'));
  });
  element.src = source.href;
  root.append(element);
}

function collect(node, into) {
  if (node.nodeType !== 1) return;
  if (node.matches(selector)) into.add(node);
  for (const child of node.querySelectorAll(selector)) into.add(child);
}
const observer = new MutationObserver(records => {
  const touched = new Set();
  for (const record of records) {
    if (record.type === 'attributes') {
      if (record.target.matches(selector)) touched.add(record.target);
    } else {
      for (const node of record.removedNodes) collect(node, touched);
      for (const node of record.addedNodes) collect(node, touched);
    }
  }
  for (const host of touched) {
    if (host.isConnected) update(host);
    else unmount(host);
  }
});
function mount() {
  observer.observe(document.body, {subtree:true, childList:true, attributes:true,
    attributeFilter:['src','sandbox','title']});
  for (const host of document.querySelectorAll(selector)) update(host);
}
function retire() {
  observer.disconnect();
  for (const host of frames.keys()) unmount(host);
}
addEventListener('pagehide', retire);
addEventListener('pageshow', event => { if (event.persisted) mount(); });
mount();
