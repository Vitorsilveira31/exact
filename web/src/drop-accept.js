const dropAccepts = n => (n.dataset.exactDrop ?? 'files').toLowerCase().match(/[^\s,]+/g);
/*text{*/const dropTexts = ['text/plain', 'text/uri-list'];
// A text field keeps the text that is dragged over it.
const dropText = (e, n) => (e.target.closest ? e.target : e.target.parentElement).closest('input,textarea,[contenteditable]') ? [] :
  dropAccepts(n).filter(token => dropTexts.includes(token) && e.dataTransfer.types.includes(token));
/*}else{*//*}text*/
// During a drag the browser tells the types of the files and not their names, so the drop checks an ending.
function dropFiles(e, n) {
  const {types, items, files} = e.dataTransfer, drop = e.type === 'drop';
  const accept = dropAccepts(n)/*text{*/.filter(token => !dropTexts.includes(token))/*}else{*//*}text*/;
  return types.includes('Files') && accept.length > 0 && (!drop || files.length > 0) &&
    (drop ? Array.from(files) : Array.from(items).filter(item => item.kind === 'file')).every(({name, type}) =>
      accept.some(token => ['files', '*/*', 'x-exact/file'].includes(token) || (
        token[0] === '.' ? !drop || name.toLowerCase().endsWith(token) :
        token.endsWith('/*') ? type.startsWith(token.slice(0, -1)) : type === token) || !drop && !type));
}
const dropFits = (e, n) => dropFiles(e, n)/*text{*/ || dropText(e, n).length > 0/*}else{*//*}text*/;
/*text{*/function textDrop(handler, files) {
  const take = files?.(handler);
  return function (event) {
    if (take && dropFiles(event, event.currentTarget)) return take.call(this, event);
    event.stopPropagation();
    return handler.call(this, readDrop(event));
  };
}
/*}else{*//*}text*/
