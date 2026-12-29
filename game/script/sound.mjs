// Sounds and tunes made from numbers, so a game ships no audio files.

/** Each: wave, start and end pitch in hertz, seconds, loudness, and how much of it is noise. */
export const SOUNDS = {
  jump: { wave: 'square', from: 220, to: 560, time: 0.16, volume: 0.35 },
  land: { wave: 'sine', from: 150, to: 60, time: 0.1, volume: 0.6, noise: 0.2 },
  step: { wave: 'triangle', from: 120, to: 80, time: 0.05, volume: 0.3, noise: 0.4 },
  coin: { wave: 'square', from: 988, to: 1319, time: 0.24, volume: 0.28, jump: 0.25 },
  shoot: { wave: 'sawtooth', from: 900, to: 180, time: 0.14, volume: 0.28 },
  hit: { wave: 'square', from: 300, to: 90, time: 0.14, volume: 0.4, noise: 0.5 },
  hurt: { wave: 'sawtooth', from: 420, to: 70, time: 0.32, volume: 0.42, noise: 0.25 },
  explode: { wave: 'sine', from: 160, to: 30, time: 0.6, volume: 0.75, noise: 0.85 },
  dash: { wave: 'sine', from: 260, to: 900, time: 0.18, volume: 0.3, noise: 0.6 },
  power: { wave: 'square', from: 330, to: 1320, time: 0.5, volume: 0.3, jump: 0.5 },
  blip: { wave: 'square', from: 660, to: 660, time: 0.05, volume: 0.25 },
  select: { wave: 'square', from: 520, to: 780, time: 0.12, volume: 0.28, jump: 0.5 },
  win: { notes: ['C5', 'E5', 'G5', 'C6'], wave: 'square', time: 0.12, volume: 0.3 },
  lose: { notes: ['G4', 'E4', 'C4', 'G3'], wave: 'triangle', time: 0.18, volume: 0.5 },
};
const WAVES = ['sine', 'square', 'sawtooth', 'triangle'];
const SEMITONE = { C: 0, D: 2, E: 4, F: 5, G: 7, A: 9, B: 11 };

/** A note's pitch: `C4`, `F#3`, `Bb5`. */
export function pitch(note) {
  const [, letter, bend, octave] = /^([A-G])([#b]?)(\d)$/.exec(note) ?? [];
  if (!letter) throw Error(`"${note}" is not a note; fix: write a letter, an optional # or b, and an octave, such as C4 or F#3`);
  return 440 * 2 ** ((SEMITONE[letter] + (bend === '#') - (bend === 'b') + 12 * (octave - 4) - 9) / 12);
}

/** The sound a game names or describes, refused if it is neither. */
export function soundOf(sound, { pitch: by = 1, volume = 1 } = {}) {
  const made = typeof sound === 'string' ? SOUNDS[sound] : sound;
  if (!made) throw Error(`there is no sound "${sound}"; fix: use ${Object.keys(SOUNDS).join(', ')}, or describe one as { wave: 'square', from: 220, to: 560, time: 0.2 }`);
  if (!WAVES.includes(made.wave ?? 'square')) throw Error(`there is no wave "${made.wave}"; fix: use ${WAVES.join(', ')}`);
  const whole = { wave: 'square', from: 440, time: 0.15, noise: 0, jump: 0, ...made, to: made.to ?? made.from ?? 440, by, volume: (made.volume ?? 0.35) * volume };
  // The page's audio stops at a number like these, so a run with no sound refuses them too.
  for (const [name, value] of Object.entries({ from: whole.from, to: whole.to, time: whole.time, noise: whole.noise, jump: whole.jump, pitch: by, volume: whole.volume })) if (!Number.isFinite(value)) throw Error(`the sound ${JSON.stringify(sound)} has ${name} ${value}; fix: give it a number`);
  if (whole.time <= 0) throw Error(`the sound ${JSON.stringify(sound)} has time ${whole.time}; fix: give its length in seconds, such as 0.2`);
  whole.notes?.forEach(pitch);
  return whole;
}

/** A lasting sound, with its pitch, loudness and roughness now. */
export function humOf({ wave = 'sawtooth', from = 110, volume = 0.3, noise = 0, ...more } = {}) {
  const [odd] = Object.keys(more);
  if (odd) throw Error(`a hum has no "${odd}"; fix: use wave, from, volume and noise`);
  if (!WAVES.includes(wave)) throw Error(`there is no wave "${wave}"; fix: use ${WAVES.join(', ')}`);
  if (![from, volume, noise].every(Number.isFinite)) throw Error(`a hum has from ${from}, volume ${volume} and noise ${noise}; fix: give each a number`);
  return { wave, from: Math.max(1, from), volume: Math.max(0, volume), noise: Math.min(1, Math.max(0, noise)) };
}

/** A tune's parts as steps: a note, `.` for a rest, `-` to hold; drums are `x` kick, `o` snare and `h` hat. */
export function tuneOf(tune) {
  const { tempo = 120, volume = 1, ...parts } = tune;
  const known = ['lead', 'harmony', 'bass', 'drums'];
  if (!(tempo > 0 && tempo < 1000) || !Number.isFinite(volume)) throw Error(`a tune has tempo ${tempo} and volume ${volume}; fix: give beats a minute, such as tempo: 120, and a loudness, such as volume: 1`);
  for (const name of Object.keys(parts)) if (!known.includes(name)) throw Error(`a tune has no part "${name}"; fix: use tempo, volume, ${known.join(', ')}`);
  const steps = Object.entries(parts).map(([name, text]) => {
    const row = name === 'drums' ? text.replace(/\s/g, '').split('') : text.trim().split(/\s+/);
    if (name === 'drums') row.forEach(hit => { if (!'xoh.'.includes(hit)) throw Error(`drums has "${hit}"; fix: use x, o, h and .`); });
    else row.forEach(note => note === '.' || note === '-' || pitch(note));
    return { name, row };
  });
  return { step: 60 / tempo / 4, volume, steps };
}

/** The page's speaker. Nothing sounds until a person has touched the page, as browsers require. */
export function speaker() {
  let audio, out, noise, playing, timer, quiet = false;
  const open = () => {
    if (!audio) {
      audio = new AudioContext();
      const soft = audio.createDynamicsCompressor();
      out = audio.createGain(); out.gain.value = quiet ? 0 : 0.6; out.connect(soft).connect(audio.destination);
      noise = audio.createBuffer(1, audio.sampleRate, audio.sampleRate);
      noise.getChannelData(0).forEach((_, i, data) => { data[i] = Math.sin(i * 12.9898 + (i * i) % 78.233) * 43758.5453 % 1; });
    }
    if (audio.state === 'suspended') audio.resume();
  };
  const envelope = (at, time, volume) => {
    const gain = audio.createGain();
    gain.gain.setValueAtTime(0, at);
    gain.gain.linearRampToValueAtTime(volume, at + Math.min(0.006, time / 4));
    gain.gain.exponentialRampToValueAtTime(0.0008, at + time);
    gain.connect(out);
    return gain;
  };
  const tone = (wave, from, to, at, time, volume, jump) => {
    const source = audio.createOscillator();
    source.type = wave;
    source.frequency.setValueAtTime(from, at);
    if (jump) source.frequency.setValueAtTime(to, at + time * jump);
    else source.frequency.exponentialRampToValueAtTime(Math.max(1, to), at + time);
    source.connect(envelope(at, time, volume));
    source.start(at); source.stop(at + time + 0.02);
  };
  const hiss = (at, time, volume, above = 0) => {
    const source = audio.createBufferSource(), filter = audio.createBiquadFilter();
    source.buffer = noise;
    filter.type = above ? 'highpass' : 'lowpass'; filter.frequency.setValueAtTime(above || 4000, at);
    if (!above) filter.frequency.exponentialRampToValueAtTime(200, at + time);
    source.connect(filter).connect(envelope(at, time, volume));
    source.start(at); source.stop(at + time + 0.02);
  };
  const sound = (named, options) => {
    if (audio?.state !== 'running') return;
    const { wave, from, to, time, volume, noise: rough, jump, notes, by } = soundOf(named, options), at = audio.currentTime;
    if (notes) return notes.forEach((note, i) => tone(wave, pitch(note) * by, pitch(note) * by, at + i * time, time * 1.6, volume));
    if (rough < 1) tone(wave, from * by, to * by, at, time, volume * (1 - rough), jump);
    if (rough) hiss(at, time, volume * rough);
  };
  const hums = new Map();
  /** Sounds while it is called each tick, following what it is given, and fades out by itself after. */
  const hum = (name, named) => {
    const { wave, from, volume, noise: rough } = humOf(named), at = audio?.currentTime;
    if (audio?.state !== 'running') return;
    if (!hums.has(name)) {
      const tone = audio.createOscillator(), air = audio.createBufferSource(), low = audio.createBiquadFilter(), gains = [audio.createGain(), audio.createGain()];
      air.buffer = noise; air.loop = true;
      tone.connect(gains[0]).connect(out); air.connect(low).connect(gains[1]).connect(out);
      for (const { gain } of gains) gain.value = 0;
      tone.start(); air.start(); hums.set(name, { tone, low, gains });
    }
    const { tone, low, gains } = hums.get(name);
    if (tone.type !== wave) tone.type = wave;
    tone.frequency.setTargetAtTime(from, at, 0.03); low.frequency.setTargetAtTime(from * 4, at, 0.03);
    [volume * (1 - rough), volume * rough].forEach((loud, i) => {
      const { gain } = gains[i];
      gain.cancelScheduledValues(at); gain.setTargetAtTime(loud * 0.5, at, 0.03); gain.setTargetAtTime(0, at + 0.12, 0.05);
    });
  };
  const music = tune => {
    const key = tune ? JSON.stringify(tune) : undefined;
    if (key === playing) return;
    playing = key; clearInterval(timer);
    if (!tune) return;
    const { step, volume, steps } = tuneOf(tune);
    let beat = 0, next = 0;
    timer = setInterval(() => {
      if (audio?.state !== 'running') return;
      if (next < audio.currentTime) next = audio.currentTime + 0.05;
      for (; next < audio.currentTime + 0.25; next += step, beat++) for (const { name, row } of steps) {
        const note = row[beat % row.length];
        if (note === '.' || note === '-') continue;
        if (name === 'drums') { if (note === 'x') tone('sine', 140, 40, next, 0.16, 0.5 * volume); else hiss(next, note === 'o' ? 0.12 : 0.04, (note === 'o' ? 0.22 : 0.1) * volume, note === 'o' ? 1200 : 7000); continue; }
        let long = 1;
        while (row[(beat + long) % row.length] === '-' && long < row.length) long++;
        const hertz = pitch(note);
        tone(name === 'bass' ? 'triangle' : name === 'lead' ? 'square' : 'sine', hertz, hertz, next, step * long * 0.95, (name === 'bass' ? 0.3 : name === 'lead' ? 0.1 : 0.12) * volume);
      }
    }, 60);
  };
  return { open, sound, hum, music, mute: () => { quiet = !quiet; if (out) out.gain.value = quiet ? 0 : 0.6; return quiet; }, rest: () => audio?.suspend(), wake: () => audio?.resume() };
}
