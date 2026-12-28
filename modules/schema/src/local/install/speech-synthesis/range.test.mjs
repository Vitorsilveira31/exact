import assert from "node:assert/strict";
import test from "node:test";
import {implementation} from "./index.mjs";

async function readAlong(seed) {
  let current;
  let cancels = 0;
  const reader = implementation({}, {
    SpeechSynthesisUtterance: class { constructor(text) { this.text = text; } },
    speechSynthesis: {
      speak(u) { current = u; },
      cancel() { cancels++; current.onerror({error: "interrupted"}); },
    },
  });
  reader.cancelSpeech();
  assert.equal(cancels, 0);
  const stream = reader.speechSynthesisState();
  const take = async () => (await stream.next()).value;
  const idle = {utterance: "", charIndex: 0, charLength: 0, paused: false};
  assert.deepEqual(await take(), idle);
  const tea = reader.speak({text: "🍵を飲む", lang: "ja-JP"});
  const first = current;
  first.onstart();
  assert.equal(first.lang, "ja-JP");
  first.onboundary({charIndex: seed === "code point offset" ? 1 : 2, charLength: 1});
  const mark = await take();
  assert.equal(mark.utterance, tea.id);
  assert.equal(first.text.slice(mark.charIndex, mark.charIndex + mark.charLength), "を");

  first.onboundary({charIndex: 4, charLength: 1});
  assert.deepEqual(await take(), {paused: false, utterance: tea.id, charIndex: 4, charLength: 1});

  const next = reader.speak({text: "本を読む", lang: "ja-JP"});
  current.onstart();
  assert.notEqual(next.id, tea.id);
  assert.deepEqual(await take(), {...idle, utterance: next.id});
  current.onboundary({charIndex: 0, charLength: 1});
  first.onboundary({charIndex: 3, charLength: 1});
  if (seed === "wrong completion") first.onend = current.onend;
  first.onend();
  first.onerror();
  current.onboundary({charIndex: 3, charLength: 2});
  current.onboundary({charIndex: 2, charLength: 0});
  assert.deepEqual(await take(), {paused: false, utterance: next.id, charIndex: 0, charLength: 1});
  current.onend();
  current.onboundary({charIndex: 1, charLength: 1});
  assert.deepEqual(await take(), idle);

  reader.cancelSpeech();
  assert.equal(cancels, 1);
  reader.speak({text: "🍵", lang: "ja-JP"});
  current.onstart();
  current.onboundary({charIndex: 0, charLength: 1});
  assert.equal((await take()).charLength, 0);
  reader.cancelSpeech();
  assert.equal(cancels, 2);
  current.onboundary({charIndex: 0, charLength: 2});
  assert.deepEqual(await take(), idle);
  const pending = stream.next();
  reader.destroy();
  assert.equal((await pending).done, true);
}

test("only the speaking utterance can move or clear a UTF-16 mark", async () => {
  await readAlong();
  await assert.rejects(readAlong("code point offset"), {code: "ERR_ASSERTION"});
  await assert.rejects(readAlong("wrong completion"), {code: "ERR_ASSERTION"});
});

async function endEach(seed) {
  const spoken = [];
  const reader = implementation({}, {
    SpeechSynthesisUtterance: class { constructor(text) { this.text = text; this.rate = 1; } },
    speechSynthesis: {
      speak(u) {
        if (u.text === "refused") throw Error("no voice");
        spoken.push(u);
      },
      cancel() {},
    },
  });
  const say = rate => ({...reader.speak({text: "明日は雨です", lang: "ja-JP", rate}), u: spoken.at(-1)});
  const end = ({id}) => reader.speechSynthesisEnd({utterance: id});

  const first = say(0.6);
  assert.equal(first.u.rate, 0.6);
  if (seed !== "no start") first.u.onstart();
  const replaced = end(first);
  const second = say(null);
  assert.equal(second.u.rate, 1);
  assert.deepEqual(await replaced, {utterance: first.id, error: "interrupted"});
  (seed === "late end" ? second : first).u.onerror({error: "interrupted"});
  first.u.onend();
  const both = Promise.all([end(second), end(second)]);
  second.u.onstart();
  second.u.onend();
  second.u.onerror({error: "synthesis-failed"});
  const finished = {utterance: second.id, error: null};
  assert.deepEqual(await both, [finished, finished]);
  assert.deepEqual(await end(second), finished);
  assert.deepEqual(await end(first), {utterance: first.id, error: "interrupted"});

  const failed = say(1);
  failed.u.onerror({error: seed === "other error" ? "canceled" : "network"});
  assert.equal((await end(failed)).error, "network");
  const waiting = say(1);
  reader.cancelSpeech();
  assert.equal((await end(waiting)).error, "canceled");
  assert.throws(() => reader.speak({text: "refused", lang: "ja-JP"}), /no voice/);
  assert.equal((await end({id: String(Number(waiting.id) + 1)})).error, "synthesis-failed");
  for (const rate of [0, 0.09, 10.1, NaN]) assert.throws(() => say(rate), /0\.1 to 10/);
  assert.throws(() => reader.speechSynthesisEnd({utterance: "unknown"}), /last utterances/);

  const [oldest, next] = Array.from({length: 32}, () => say(10));
  const current = say(1);
  assert.equal((await end(oldest)).error, "canceled");
  current.u.onend();
  assert.throws(() => end(oldest), /last utterances/);
  assert.equal((await end(next)).error, "canceled");
  const open = end(say(1));
  reader.destroy();
  assert.equal((await open).error, "canceled");
}

test("each utterance answers once how it ended", async () => {
  await endEach();
  for (const seed of ["no start", "late end", "other error"])
    await assert.rejects(endEach(seed), {code: "ERR_ASSERTION"}, seed);
});

test("queued speech changes the mark only on start and ends independently", async () => {
  const spoken = [];
  const reader = implementation({}, {
    SpeechSynthesisUtterance: class {},
    speechSynthesis: {speak(u) { spoken.push(u); }, cancel() {}},
  });
  const say = queue => {
    const {id} = reader.speak({text: "Tea", lang: "en", queue});
    return {id, u: spoken.at(-1), end: reader.speechSynthesisEnd({utterance: id})};
  };
  const stream = reader.speechSynthesisState();
  const current = async () => (await stream.next()).value.utterance;
  const a = say();
  assert.equal(await current(), "");
  a.u.onstart();
  const b = say(true);
  assert.equal(await current(), a.id);
  a.u.onend();
  assert.equal((await a.end).error, null);
  assert.equal((await reader.speechSynthesisState().next()).value.utterance, a.id);
  b.u.onstart();
  assert.equal(await current(), b.id);
  const c = say(true);
  say();
  c.u.onstart();
  assert.equal(await current(), "");
  assert.equal((await b.end).error, "interrupted");
  assert.equal((await c.end).error, "canceled");
  reader.destroy();
});

test("pause follows the current voice callback and replacement clears it", async () => {
  const spoken = [];
  const engine = {
    speak(u) { spoken.push(u); },
    cancel() {},
    speaking: true,
    paused: false,
    getVoices() { return []; },
    pause() { this.paused = true; },
    resume() { this.paused = false; },
  };
  const reader = implementation({}, {SpeechSynthesisUtterance: class {}, speechSynthesis: engine});
  async function sample() {
    const stream = reader.speechSynthesisState();
    const {value} = await stream.next();
    stream.return();
    return value;
  }
  const args = {text: "Tea time", lang: "en"};
  const a = reader.speak(args);
  const b = reader.enqueueSpeech(args);
  const [first, second] = spoken;
  first.onstart();
  first.onboundary({charIndex: 4, charLength: 4});
  const mark = {utterance: a.id, charIndex: 4, charLength: 4, paused: false};
  assert.throws(() => reader.speak({...args, voice: "missing"}), {code: "invalidArgument"});
  assert.throws(() => reader.speak({...args, lang: ""}));
  assert.throws(() => reader.speak({...args, lang: "bad tag"}));
  assert.deepEqual(await sample(), mark);
  assert.equal(reader.pauseSpeech(b), false);
  assert.equal(reader.resumeSpeech(a), false);
  engine.speaking = false;
  assert.equal(reader.pauseSpeech(a), false);
  engine.speaking = true;
  assert.equal(reader.pauseSpeech(a), true);
  assert.deepEqual(await sample(), mark);
  assert.equal(reader.pauseSpeech(a), false);
  first.onpause();
  first.onboundary({charIndex: 0, charLength: 3});
  assert.equal(reader.resumeSpeech(a), true);
  assert.deepEqual(await sample(), {...mark, paused: true});
  first.onresume();
  assert.deepEqual(await sample(), mark);
  first.onend();
  assert.equal(reader.pauseSpeech(a), false);
  second.onstart();
  assert.equal((await sample()).utterance, b.id);
  assert.equal(spoken.length, 2);
  const pause = engine.pause;
  engine.pause = () => {};
  assert.equal(reader.pauseSpeech(b), false);
  engine.pause = pause;
  reader.pauseSpeech(b);
  second.onpause();
  const c = reader.speak(args);
  spoken[2].onstart();
  assert.equal(engine.paused, false);
  assert.equal(reader.resumeSpeech(b), false);
  second.onpause();
  second.onend();
  assert.deepEqual(await sample(), {...mark, utterance: c.id, charIndex: 0, charLength: 0});
  reader.destroy();
});

test("an absent saved voice is refused until it returns", async () => {
  const engine = new EventTarget();
  const chosen = {voiceURI: "tea", name: "Tea", lang: "ja-JP", default: true, localService: true};
  let installed = [], spoken = [];
  engine.getVoices = () => installed;
  engine.speak = u => spoken.push(u);
  engine.cancel = () => {};
  const reader = implementation({}, {SpeechSynthesisUtterance: class {}, speechSynthesis: engine});
  const voices = reader.speechSynthesisVoices();
  const args = {text: "茶", lang: "ja-JP", voice: "tea"};
  assert.deepEqual((await voices.next()).value, []);
  for (const list of [[chosen], [], [chosen]]) {
    installed = list;
    engine.dispatchEvent(new Event("voiceschanged"));
    assert.deepEqual((await voices.next()).value, list.map(v => ({...v, quality: "default"})));
    if (list.length) reader.enqueueSpeech(args);
    else assert.throws(() => reader.speak(args), {code: "invalidArgument"});
  }
  const warm = reader.speechSynthesisVoices();
  assert.equal((await warm.next()).value[0].voiceURI, "tea");
  warm.return();
  assert.deepEqual(spoken.map(u => u.voice), [chosen, chosen]);
  reader.destroy();
  assert.equal((await voices.next()).done, true);
  engine.getVoices = () => assert.fail("still observing");
  engine.dispatchEvent(new Event("voiceschanged"));
});

test("voice discovery and speech give the same refusal without a synthesizer", () => {
  const reader = implementation({}, {});
  const reason = /Speech requires a voice, text and language/;
  assert.throws(() => reader.speak({text: "Tea", lang: "en"}), reason);
  assert.throws(() => reader.speechSynthesisVoices(), reason);
  reader.destroy();
});
