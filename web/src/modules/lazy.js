// The batches of files that each lazy import needs beyond those of the provider.
const files = /*files*/{};
const loads = {};
/*common{*/
// The bundler exports only `default` from the file of a CommonJS module. This adds the other names, as
// the bundler does for an import within one file. `node` says whether Node's rules give the importer
// the whole of `module.exports` as `default`.
const named = (module, node) => {
  const names = module == null ? {} : Object.create(Object.getPrototypeOf(module));
  if (node || !module?.__esModule) Object.defineProperty(names, "default", {value: module, enumerable: true});
  if (module && typeof module === "object" || typeof module === "function") {
    for (const key of Object.getOwnPropertyNames(module)) {
      if (Object.hasOwnProperty.call(names, key)) continue;
      // A `Proxy` can name a property that it does not describe.
      const {enumerable} = Object.getOwnPropertyDescriptor(module, key) ?? {enumerable: true};
      Object.defineProperty(names, key, {get: () => module[key], enumerable});
    }
  }
  return names;
};
/*}else{*//*}common*/// Like the browser's own import, load a file once. A failed load is tried again at the next call.
export const __exactImport = (name/*common{*/, node/*}else{*//*}common*/) => (loads[name] || (loads[name] =
  pinnedAll(files[name].map(batch => batch.map(([file, integrity]) => [new URL(file, import.meta.url).href, integrity])))
    .catch(error => { delete loads[name]; throw error; })))/*common{*/
  .then(module => node === undefined ? module : named(module.default, node))/*}else{*//*}common*/;
