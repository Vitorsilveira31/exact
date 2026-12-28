import { readMicrophone } from "local/microphone"

type Heard = { state: string; missed: number; claps: number[] }

const QUIET_MS = 50

/** The times of the claps since the last call. A clap is loud after 50 quiet milliseconds. */
export async function hearClaps(): Promise<Heard> {
  const { samples, sampleRate, clockMs, repeated, missed, state } = await readMicrophone({ overlapMs: QUIET_MS })
  const claps: number[] = []
  if (clockMs !== null) {
    const sound = new DataView(samples.buffer, samples.byteOffset, samples.byteLength)
    const quiet = (QUIET_MS * sampleRate) / 1000
    let loud = -quiet
    for (let i = 0; i * 4 < sound.byteLength; i++) {
      const level = Math.abs(sound.getFloat32(i * 4, true))
      if (level < 0.1) continue
      if (i >= repeated && i - loud >= quiet) claps.push(clockMs + (i * 1000) / sampleRate)
      loud = i
    }
  }
  return { state, missed, claps }
}
