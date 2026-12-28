for (let n = 0; !hidden && r.isConnected; n++) {
  const now = c.now();
  let t;
  for (const row of T) {
    if (row.d === 0 && row.at <= now && (!t || row.at < t.at)) t = row;
  }
  if (!t) break;
  if (n >= limit) throw Error('Too many change tasks in one sample');
  t.at = Infinity;
  if (turn(t.f) === 'CommitRefused') break;
}
