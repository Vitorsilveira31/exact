/*login{*//*}else{*/let pickerHost;
/*}login*//*kinds{*/// The entries of `accept` that `file_filter` in kernel/schema/src/control.rs reads, or the others.
function fileKinds({accept}, read = true) {
  return accept.split(',').map(kind => kind.replace(/^\p{White_Space}+|\p{White_Space}+$/gu, '')).filter(kind => kind && read ===
    (/^(\*|image|audio|video)\/\*$/i.test(kind) || /^(\.[^\p{White_Space}/\\*]+|(?!\.)[\w!#$%&'+.^`|~-]+\/[\w!#$%&'+.^`|~-]+)$/u.test(kind)));
}
/*}else{*//*}kinds*//*folder{*/// For a folder the browser leaves `accept` to the page and keeps an order of its own.
function folderFiles(input) {
  const kinds = fileKinds(input).map(kind => kind.toLowerCase()), path = file => file.webkitRelativePath;
  return Array.from(input.files).filter(({name, type}) => !kinds.length || kinds.some(kind =>
    kind === '*/*' || (kind[0] === '.' ? name.toLowerCase().endsWith(kind) :
      kind.endsWith('/*') ? type.toLowerCase().startsWith(kind.slice(0, -1)) : type.toLowerCase() === kind)
  )).sort((a, b) => path(a) < path(b) ? -1 : +(path(a) > path(b)));
}
/*}else{*//*}folder*//*warn{*/// A picker that `showPicker` opens sends no click, so this reads the list as the picker closes.
for (const type of ['change', 'cancel']) r.addEventListener(type, ({target}) => {
  const ignored = target.type === 'file' ? fileKinds(target, false) : [];
  if (ignored.length) console.warn('exact: a file input ignores this in `accept`:', ignored.join(', '));
}, true);
/*}else{*//*}warn*/function fileChange(handler, read/*input{*/ = ({target, type}) => {
  // Clearing the picker empties its FileList.
  const files = /*folder{*/target.webkitdirectory ? folderFiles(target) : /*}else{*//*}folder*/Array.from(target.files);
  // The browser fires input then change. A listener added during input runs
  // after any bound change action has read the files and cleared the picker.
  const clear = () => target.value &&= '';
  if (type === 'input') target.addEventListener('change', clear, {once: true});
  else clear();
  return {target, files};
}/*}else{*//*}input*/) {
  return async function (event) {
    event.stopPropagation();
    const data = read(event), node = data.target, key = node._k ?? node.dataset.k;
    /*folder{*/if (node.webkitdirectory && data.files.length > 10000) {
      // The browser sends `input` and then `change` for one choice, and only the first reports it.
      const told = event.type === 'change' && node._tooMany;
      node._tooMany = event.type === 'input';
      if (told) return;
      console.error('exact: the folder holds more than 10,000 files');
      node.dispatchEvent(Object.assign(new Event('error'), {message: 'too-many-files'}));
      return;
    }
    /*}else{*//*}folder*//*login{*/if (accountHold) return;
    const gen = accountGen, host = await $modReady;
    if (gen !== accountGen) return;
    const app = await host.dataSources();/*}else{*/const app = pickerHost ??= await (await $modReady).dataSources();/*}login*/
    const gone = () => /*login{*/gen !== accountGen || /*}else{*//*}login*/!node.isConnected || node._retired || !r.contains(node) || (node._k ?? node.dataset.k) !== key;
    if (gone()) return;
    if (!app.pickFiles) throw Error('Provide pickFiles on app-sources');
    const picked = await app.pickFiles(data.files);
    if (gone()) return;
    if (!Array.isArray(picked)) throw Error('pickFiles must return an array');
    return handler.call(this, {...data, picked, stopPropagation() {}});
  };
}
/*drag{*/function fileDrop(handler) {
  return async function (event) {
    const data = readDrop(event);
    try {
      await fileChange(handler, () => data).call(this, event);
    } catch (error) {
      // The action did not hear the drop, so the target must not stay marked.
      data.target._drag?.dragleave?.(data);
      throw error;
    }
  };
}
/*}else{*//*}drag*//*paste{*/function filePaste(handler) {
  // Text must reach the action before the field, which cannot wait for the module.
  const take = fileChange(handler, event => event);
  return function (event) { return (event.files.length ? take : handler).call(this, event); };
}
/*}else{*//*}paste*/
