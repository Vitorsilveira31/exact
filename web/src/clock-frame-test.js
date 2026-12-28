function armTestFrame(t, now) {
  if (!globalThis.exactClock || t.k === null) return;
  t.base = now;
  t.beat = 1;
  t.at = now + 1000 / 60;
}
function nextTestFrame(t) {
  frameNow = t.base + t.beat * 1000 / 60;
  t.at = t.base + ++t.beat * 1000 / 60;
}
