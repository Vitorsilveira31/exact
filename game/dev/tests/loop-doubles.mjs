import { readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

/** Deterministic in-memory O14 instance double for testing every reload law & failure mode. */
export function makeDoubleFactory(behaviors) {
  let spawned = 0;
  return async genInfo => {
    const id = ++spawned;
    const cfg = behaviors(genInfo, id) ?? {};
    let state = { tick: cfg.startTick ?? 0, hash: cfg.startHash ?? `h-${genInfo.gen}`, held: false };
    let ended = false;
    return {
      async call(op, payload = {}) {
        if (ended) throw new Error('ended');
        if (cfg.failAt === op) throw new Error(cfg.failMessage ?? `seeded failure at ${op}`);
        if (cfg.delayAt === op) await Bun.sleep(cfg.delayMs ?? 50);
        if (op === 'warm') return { ok: true, op, surface: Boolean(payload.surface) };
        if (op === 'start') {
          state = { tick: 0, hash: cfg.startHash ?? `start-${genInfo.gen}`, held: false };
          return { ok: true, op, tick: 0, hash: state.hash };
        }
        if (op === 'hold') {
          state.held = true;
          return { ok: true, op, tick: state.tick, hash: state.hash };
        }
        if (op === 'carry') {
          return {
            ok: true,
            op,
            tick: state.tick,
            hash: state.hash,
            save_hex: `53415645${String(state.tick).padStart(4, '0')}`,
            held: '0:left',
          };
        }
        if (op === 'adopt') {
          const outcome = cfg.outcome ?? 'continued';
          const paused = Boolean(cfg.paused);
          state = {
            tick: outcome === 'restarted' ? 0 : cfg.adoptTick ?? 10,
            hash: cfg.adoptHash ?? `adopted-${genInfo.gen}`,
            held: true,
          };
          return {
            ok: true,
            op,
            outcome,
            refusal: outcome === 'restarted' ? (cfg.refusal ?? 'identity mismatch') : null,
            tick: state.tick,
            hash: state.hash,
            paused,
            ticks_run: paused ? 0 : 1,
            fork_hash: cfg.forkHash ?? `fork-${genInfo.gen}`,
          };
        }
        if (op === 'draw') return { ok: true, op, drawn: true, frame_bytes: 128 };
        if (op === 'show') {
          state.held = false;
          return { ok: true, op, tick: state.tick, hash: state.hash };
        }
        if (op === 'resume') {
          state.held = false;
          return { ok: true, op, tick: state.tick, hash: state.hash };
        }
        if (op === 'forked') return { ok: true, op, save_hex: `464f524b${genInfo.gen}` };
        if (op === 'step') {
          state.tick += payload.ticks ?? 1;
          return { ok: true, op, tick: state.tick, hash: state.hash };
        }
        if (op === 'end') {
          ended = true;
          return { ok: true, op };
        }
        throw new Error(`unexpected op ${op}`);
      },
      async end() {
        ended = true;
      },
      kill() {
        ended = true;
      },
    };
  };
}

/** A build whose second run waits until the test releases it. */
export function pauseFirstReload() {
  const started = Promise.withResolvers();
  const release = Promise.withResolvers();
  const sources = [];
  return {
    started: started.promise,
    release: release.resolve,
    sources,
    async build({ genDir, snapshotDir }) {
      const source = readFileSync(join(snapshotDir, 'src/lib.rs'), 'utf8');
      sources.push(source);
      if (sources.length === 2) {
        started.resolve();
        await release.promise;
      }
      const artifact = join(genDir, 'game.bin');
      writeFileSync(artifact, source);
      return { ok: true, compileMs: 1, artifact };
    },
  };
}
