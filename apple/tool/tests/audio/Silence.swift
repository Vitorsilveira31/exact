private func silence(seconds: Double, at file: URL) throws {
  let format = AVAudioFormat(standardFormatWithSampleRate: 8000, channels: 1)!
  let frames = AVAudioFrameCount(8000 * seconds)
  let buffer = AVAudioPCMBuffer(pcmFormat: format, frameCapacity: frames)!
  buffer.frameLength = buffer.frameCapacity
  buffer.floatChannelData![0].initialize(repeating: 0, count: Int(buffer.frameLength))
  let output = AVAudioFormat(
    commonFormat: .pcmFormatInt16, sampleRate: 8000, channels: 1, interleaved: true)!
  try AVAudioFile(forWriting: file, settings: output.settings).write(from: buffer)
}
