import assert from "node:assert/strict";
import test from "node:test";
import {roster} from "./index.mjs";

function page() {
  const opened = [], log = [], listeners = new Set();
  const mediaDevices = {
    getUserMedia(constraints) {
      const {promise, resolve, reject} = Promise.withResolvers();
      const track = {stopped: false, stop() { this.stopped = true; }};
      opened.push({track, constraints, grant: () => resolve({getTracks: () => [track]}), reject});
      return promise;
    },
  };
  const document = {
    hidden: false,
    defaultView: {navigator: {mediaDevices}},
    addEventListener: (_, fn) => listeners.add(fn),
    removeEventListener: (_, fn) => listeners.delete(fn),
    createElement(kind) {
      return {
        kind, style: {}, videoWidth: 640, videoHeight: 480,
        remove() {}, async play() {},
        getContext() { return {drawImage: video => { this.frame = video.srcObject; }}; },
      };
    },
  };
  const element = {ownerDocument: document, append(child) { this.child = child; }};
  const events = {emit: (name, value) => log.push([name, value])};
  const view = new roster["camera-preview"].view({element, events, props: {}});
  const hide = hidden => {
    document.hidden = hidden;
    for (const listener of listeners) listener();
  };
  return {view, opened, log, element, hide};
}

test("review holds the selected frame with the camera off until retake", async () => {
  const {view, opened, log, element, hide} = page();
  assert.equal(opened[0].constraints.audio, false);
  opened[0].grant();
  await view.ready;
  assert.deepEqual(log.at(-1), ["phase", "live"]);
  const frame = element.child.srcObject;
  view.command("shutter");
  assert.deepEqual(log.at(-1), ["phase", "review"]);
  assert.equal(element.child.frame, frame);
  assert.equal(opened[0].track.stopped, true);
  hide(true);
  hide(false);
  assert.equal(opened.length, 1);
  view.setProps({front: true});
  assert.equal(opened.length, 1);
  view.command("retake");
  assert.deepEqual(log.at(-1), ["phase", "starting"]);
  assert.equal(opened[1].constraints.video.facingMode.ideal, "user");
  opened[1].grant();
  await view.ready;
  assert.deepEqual(log.at(-1), ["phase", "live"]);
  hide(true);
  assert.equal(opened[1].track.stopped, true);
  hide(false);
  view.destroy();
  opened[2].grant();
  await view.ready;
  assert.equal(opened[2].track.stopped, true);
  hide(false);
  assert.equal(opened.length, 3);
});

test("a late camera cannot replace a newer lens or hide its failure", async () => {
  const {view, opened, log} = page();
  const first = view.ready;
  view.setProps({front: true});
  assert.equal(opened[1].constraints.video.facingMode.ideal, "user");
  opened[1].reject(Error("camera busy"));
  await view.ready;
  assert.equal(log.at(-1)[0], "unavailable");
  opened[0].grant();
  await first;
  assert.equal(opened[0].track.stopped, true);
  assert.equal(log.at(-1)[0], "unavailable");
  view.destroy();
});

test("shutter waits for both video dimensions", async () => {
  const {view, opened, log, element} = page();
  opened[0].grant();
  await view.ready;
  const video = element.child;
  for (const [width, height] of [[0, 480], [640, 0]]) {
    video.videoWidth = width;
    video.videoHeight = height;
    view.command("shutter");
    assert.equal(element.child, video);
    assert.equal(opened[0].track.stopped, false);
    assert.deepEqual(log.at(-1), ["phase", "live"]);
  }
  video.videoHeight = 480;
  view.command("shutter");
  assert.deepEqual(log.at(-1), ["phase", "review"]);
  view.destroy();
});
