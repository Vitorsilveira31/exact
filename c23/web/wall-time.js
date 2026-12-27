// A host session has one random seed, even across refresh and bfcache.
// Date.now and the monotonic clock may round on opposite sides of a tick.
export function wallTime(ex,write,elapsed,refresh) {
  const seed=crypto.getRandomValues(new Uint32Array(1))[0];
  let epoch,last,stop;
  function sample() {
    // Reporter measurements use performance.now() from the document
    // origin. Keep their epoch aligned with the reporting handshake.
    const base=SENTRY ? Math.floor(performance.timeOrigin) : Math.round(Date.now()-elapsed());
    if (epoch===undefined || Math.abs(base-epoch)>1) epoch=base;
    const format=Intl.DateTimeFormat().resolvedOptions();
    const place=new Intl.Locale(format.locale);
    const week=place.getWeekInfo?.() ?? place.weekInfo;
    const locale=navigator.language;
    const resolved=LOCALIZED ? document.documentElement.lang : locale;
    const zone=globalThis.exactClock?.timeZone ?? format.timeZone;
    const data=JSON.stringify([epoch,-new Date().getTimezoneOffset(),seed,week?.firstDay ?? 7,
      locale,format.locale,resolved,zone,document.documentElement.dir || 'ltr']);
    if (data===last) return false;
    const ptr=write(data);
    if (!ptr || !ex.ex_wall(ptr,new TextEncoder().encode(data).length)) return false;
    last=data;
    return true;
  }
  function update() {
    if (stop && sample()) refresh();
  }
  sample();
  stop=watchWallTime(update);
  window.addEventListener('pagehide',()=>{stop?.(); stop=null;});
  window.addEventListener('pageshow',()=>{
    if (stop) return;
    stop=watchWallTime(update);
    update();
  });
  return update;
}
