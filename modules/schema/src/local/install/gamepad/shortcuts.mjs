import assert from "node:assert/strict";
import test from "node:test";
import {implementation} from "./index.mjs";

test("each reader follows changes until it stops, even after access was denied", async () => {
  const listeners = {gamepadconnected: new Set(), gamepaddisconnected: new Set()};
  let devices;
  const provider = implementation({}, {
    navigator: {getGamepads() {
      if (!devices) throw new DOMException("Denied", "SecurityError");
      return devices;
    }},
    addEventListener(type, handler) { listeners[type].add(handler); },
    removeEventListener(type, handler) { assert.ok(listeners[type].delete(handler)); },
  });
  const first = provider.gamepadShortcuts(), second = provider.gamepadShortcuts();
  assert.deepEqual((await first.next()).value, []);
  assert.deepEqual((await second.next()).value, []);
  for (const set of Object.values(listeners)) assert.equal(set.size, 2);
  const pending = first.next();
  devices = [{connected: true, mapping: "standard", buttons: [{}]}];
  for (const connect of listeners.gamepadconnected) connect();
  assert.deepEqual((await pending).value, ["GamepadA"]);
  assert.deepEqual((await second.next()).value, ["GamepadA"]);

  await first.return();
  for (const set of Object.values(listeners)) assert.equal(set.size, 1);
  for (const connect of listeners.gamepadconnected) connect();
  const change = second.next();
  devices = [];
  for (const disconnect of listeners.gamepaddisconnected) disconnect();
  assert.deepEqual((await change).value, []);
  await second.return();
  for (const set of Object.values(listeners)) assert.equal(set.size, 0);

  const last = provider.gamepadShortcuts();
  await last.next();
  const closed = last.next();
  provider.destroy();
  assert.ok((await closed).done);
  for (const set of Object.values(listeners)) assert.equal(set.size, 0);
});
