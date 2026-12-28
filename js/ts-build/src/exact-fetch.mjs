import { fetch as request, readBody } from "exact:http"

export async function fetch(url, options = {}) {
  if (typeof readBody !== "function") throw new TypeError("Call exact:fetch in a dataActor source")
  const head = await request(url, options, true)
  let locked = false
  let closed = false
  let pending

  async function cancel() {
    if (!closed) {
      closed = true
      readBody(head, true)
    }
  }

  async function pull() {
    if (!closed) {
      try {
        const bytes = await readBody(head)
        if (!closed && bytes) return { done: false, value: new Uint8Array(bytes) }
        closed = true
      } catch (e) {
        await cancel()
        throw e
      }
    }
    return { done: true, value: undefined }
  }

  function getReader() {
    if (locked) throw new TypeError("Response body already has a reader")
    locked = true
    return {
      read() {
        pending = pending ? pending.then(pull) : pull()
        return pending
      },
      cancel
    }
  }

  const body = {
    getReader,
    async cancel() {
      if (locked) throw new TypeError("Cancel through the reader")
      await cancel()
    },
    [Symbol.asyncIterator]() {
      const reader = getReader()
      return {
        next: reader.read,
        async return() {
          await cancel()
          return { done: true, value: undefined }
        }
      }
    }
  }
  return Object.freeze({ ...head, body })
}
