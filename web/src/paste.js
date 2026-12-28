// Capture runs before the listener of the Markdown editor, which still needs the event.
/*clipboard{*/function readPaste(n, run) {
  return e => {
/*}else{*/function attachPaste(n, run) {
  n.addEventListener('paste', e => {
/*}clipboard*/    const data = e.clipboardData;
    if (!data || n.readOnly || n.disabled) return;
    const text = data.getData('text/plain'), html = data.getData('text/html'), [file] = data.files;
    if (!text && !file) return;
    // Browsers name a picture without a file `image.png`. Office apps copy one of their text,
    // and a browser can copy an image's address beside it.
    const drawn = text && data.files.length === 1 && file.name === 'image.png' && !text.includes(file.name)
      && !(/^https?:\S+$/.test(text) && /<img/i.test(html));
    const files = drawn ? [] : Array.from(data.files);
    if (files.length) e.preventDefault();
    run({
      target: n, text, files, picked: [],
      /*html{*/html: html && html.length <= 1048576 ? html : null,/*}else{*//*}html*/
      preventDefault: () => e.preventDefault(), stopPropagation() {},
    });
/*clipboard{*/};
}
function attachPaste(n, run) {
  n.addEventListener('paste', readPaste(n, run), true);
}
/*}else{*/  }, true);
}
/*}clipboard*/