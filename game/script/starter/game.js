// A small whole game: catch what falls. Replace it with yours.
const SPEED = 5, CATCHER = 60;

export default {
  title: 'Catch',
  size: [640, 360],

  // The first state. Keep everything that changes in it, as plain data.
  start: g => ({ x: g.width / 2, drops: [], score: 0, lives: 3, flash: 0 }),

  // Runs 60 times a second. Only here does `s` change.
  update(s, g) {
    if (s.lives === 0) { if (g.pressed('a') || g.pointer.pressed) g.restart(); return; }
    s.x = Math.max(CATCHER / 2, Math.min(g.width - CATCHER / 2, s.x + g.move.x * SPEED));
    s.flash = Math.max(0, s.flash - g.dt * 4);
    if (g.tick % 45 === 0) s.drops.push({ x: g.random(20, g.width - 20), y: -10 });
    for (const drop of s.drops) drop.y += 2 + s.score * 0.05;
    s.drops = s.drops.filter(drop => {
      if (drop.y > 320 && drop.y < 335 && Math.abs(drop.x - s.x) < CATCHER / 2 + 8) { s.score++; s.flash = 1; g.sound('coin'); return false; }
      if (drop.y > g.height) { s.lives--; g.sound(s.lives ? 'hurt' : 'lose'); return false; }
      return true;
    });
    g.saved.best = Math.max(g.saved.best ?? 0, s.score);
  },

  // Draws `s` with the web's Canvas 2D, in game pixels.
  draw(ctx, s, g) {
    const sky = ctx.createLinearGradient(0, 0, 0, g.height);
    sky.addColorStop(0, '#1b2a5a'); sky.addColorStop(1, '#e58a6a');
    ctx.fillStyle = sky; ctx.fillRect(0, 0, g.width, g.height);
    ctx.fillStyle = '#ffe08a';
    for (const drop of s.drops) { ctx.beginPath(); ctx.arc(drop.x, drop.y, 8, 0, Math.PI * 2); ctx.fill(); }
    ctx.fillStyle = s.flash ? '#fff' : '#cfe4ff';
    ctx.beginPath(); ctx.roundRect(s.x - CATCHER / 2, 330, CATCHER, 10, 5); ctx.fill();
    ctx.fillStyle = '#fff'; ctx.font = '600 18px system-ui';
    ctx.fillText(`${s.score}`, 16, 28);
    ctx.textAlign = 'right'; ctx.fillText('♥'.repeat(s.lives), g.width - 16, 28);
    if (s.lives === 0) { ctx.textAlign = 'center'; ctx.fillText(`${s.score} caught. Best ${g.saved.best}. Press Space`, g.width / 2, 170); }
  },
};
