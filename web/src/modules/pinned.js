// Populate the browser module map with an integrity-checked response before
// importing the exact same URL. No blob, eval, or mutable "latest" path.
// WebKit ignores integrity on a modulepreload link but checks it on a script.
export function pinned(url, integrity) {
  return new Promise((resolve, reject) => {
    const script = document.createElement("script");
    if (!("integrity" in script)) return reject(new Error("integrity unavailable"));
    script.type = "module";
    /*split{*/script.async = false;
    /*}else{*//*}split*/script.integrity = integrity;
    const asset = new URL(url, document.baseURI);
    if (asset.origin !== location.origin || !/\/exact-pkg\/local\/[a-z0-9-]+\//*split{*/(?:[a-f0-9]{64}|[a-f0-9]{12}\/[a-z0-9-]+)/*}else{*/[a-f0-9]{64}/*}split*/\.mjs$/.test(asset.pathname))
      return reject(new Error("invalid provider URL"));
    script.src = asset.href;
    script.onload = () => { script.remove(); resolve(import(script.src)); };
    script.onerror = () => { script.remove(); reject(new Error("Provider missing or changed: " + url)); };
    document.head.append(script);
  });
}/*split{*/
// Load the files of a split provider in batches, whose files run in order. A file waits for the
// batch of those that it imports, or it could request one of them without its integrity.
export async function pinnedAll(batches) {
  let modules;
  for (const files of batches) modules = await Promise.all(files.map(([url, integrity]) => pinned(url, integrity)));
  return modules.pop();
}/*}else{*//*}split*/
