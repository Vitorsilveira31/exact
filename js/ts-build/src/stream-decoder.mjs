// Keep only a trailing prefix of a valid UTF-8 character. Let the native
// decoder report malformed sequences immediately, including a bad second byte.
function complete(bytes) {
  const n = bytes.length
  let i = n - 1
  while (i >= 0 && i >= n - 3 && (bytes[i] & 0xc0) === 0x80) i--
  if (i < 0 || i < n - 3) return n
  const b = bytes[i]
  if (b < 0xc2 || b > 0xf4) return n
  const size = b < 0xe0 ? 2 : b < 0xf0 ? 3 : 4
  if (n - i >= size) return n
  const second = bytes[i + 1]
  if ((b === 0xe0 && second < 0xa0) || (b === 0xed && second >= 0xa0) ||
      (b === 0xf0 && second < 0x90) || (b === 0xf4 && second >= 0x90)) return n
  return i
}

class StreamingDecoder {
  constructor(label, options) {
    this.native = new TextDecoder(label, options)
  }
  get encoding() { return this.native.encoding }
  get fatal() { return this.native.fatal }
  get ignoreBOM() { return this.native.ignoreBOM }

  decode(input, options) {
    const stream = options?.stream
    if (this.encoding !== "utf-8" || (!stream && !this.tail && !this.next)) return this.native.decode(input)
    if (input !== undefined && !ArrayBuffer.isView(input) && !(input instanceof ArrayBuffer)) {
      throw new TypeError("TextDecoder requires a byte buffer")
    }
    let bytes = ArrayBuffer.isView(input)
      ? new Uint8Array(input.buffer, input.byteOffset, input.byteLength)
      : new Uint8Array(input)
    if (this.tail?.length) {
      const joined = new Uint8Array(this.tail.length + bytes.length)
      joined.set(this.tail)
      joined.set(bytes, this.tail.length)
      bytes = joined
    }
    const end = stream ? complete(bytes) : bytes.length
    const decoder = this.next || this.native
    this.tail = this.next = undefined
    const text = decoder.decode(bytes.subarray(0, end))
    if (stream) {
      if (end < bytes.length) this.tail = bytes.slice(end)
      if (decoder !== this.native) this.next = decoder
      else if (end) this.next = new TextDecoder("utf-8", { fatal: this.fatal, ignoreBOM: true })
    }
    return text
  }
}
export { StreamingDecoder as TextDecoder }
