import AVFoundation

struct LocalWindowCapture_WindowAudioScopeArgs {}
enum WindowAudioScope: String {
  case application
  case processTree = "process-tree"
}

private let receivedAudio = OSAllocatedUnfairLock(initialState: [CMTime]())

private func receiveAudio(_ sample: WindowAudio.Sample) {
  dispatchPrecondition(condition: .notOnQueue(.main))
  precondition(sample.buffer.numSamples == 480)
  precondition(sample.captureTime == sample.buffer.presentationTimeStamp)
  let time = sample.captureTime
  receivedAudio.withLock { $0.append(time) }
}

extension SCStream {
  fileprivate func sendAudio(_ tick: Int64, type: SCStreamOutputType = .audio) async {
    let output = sound!
    await withCheckedContinuation { done in
      soundQueue!.async { [self] in
        let format = AVAudioFormat(standardFormatWithSampleRate: 48_000, channels: 1)!
        let silence = [Float](repeating: 0, count: 480)
        let bytes = try! CMBlockBuffer(length: 480 * MemoryLayout<Float>.size)
        try! silence.withUnsafeBytes { try bytes.replaceDataBytes(with: $0) }
        let timing = CMSampleTimingInfo(
          duration: CMTime(value: 1, timescale: 48_000),
          presentationTimeStamp: CMTime(value: tick, timescale: 48_000), decodeTimeStamp: .invalid)
        let sample = try! CMSampleBuffer(
          dataBuffer: bytes, formatDescription: format.formatDescription, numSamples: 480,
          sampleTimings: [timing], sampleSizes: [MemoryLayout<Float>.size])
        output.stream(self, didOutputSampleBuffer: sample, of: type)
        done.resume()
      }
    }
  }
}

@main struct Main {
  @MainActor static func main() async throws {
    guard #available(macOS 15.2, *) else { return }
    DispatchQueue.global().asyncAfter(deadline: .now() + 10) { fatalError("audio timed out") }
    let picker = SCContentSharingPicker.shared
    let module = WindowCaptureModule()
    let scope = try await module.windowAudioScope(context: CallContext(), args: .init())
    precondition(scope == .application && !picker.isActive)
    let consumer = Keeper()
    module.consumer = consumer
    var pictures = consumer.received.stream.makeAsyncIterator()
    var starts = SCStream.starts.stream.makeAsyncIterator()
    var stops = picker.stops.stream.makeAsyncIterator()

    for failure in [SCContentFilter.Audio.missingOwner, .refused, .failedStart] {
      var state = module.windowCapture(context: CallContext()).makeAsyncIterator()
      picker.observer!.contentSharingPicker(picker, didUpdateWith: .init(audio: failure), for: nil)
      _ = await stops.next()
      let end = await state.next()
      precondition(end?.reason == "audio-unavailable" && !picker.isActive)
    }

    var interrupted = module.windowCapture(context: CallContext()).makeAsyncIterator()
    picker.observer!.contentSharingPicker(picker, didUpdateWith: .init(audio: .on), for: nil)
    let closed = await starts.next()!
    let error = NSError(domain: SCStreamErrorDomain, code: SCStreamError.noCaptureSource.rawValue)
    picker.observer!.stream(closed, didStopWithError: error)
    _ = await stops.next()
    let ended = await interrupted.next()
    precondition(ended?.state == "ended" && ended?.reason == "window-closed" && closed.stopped)
    await closed.sendAudio(80_000)

    var state = module.windowCapture(context: CallContext()).makeAsyncIterator()
    picker.observer!.contentSharingPicker(picker, didUpdateWith: .init(audio: .on), for: nil)
    let stream = await starts.next()!
    var sizes = stream.sizes.stream.makeAsyncIterator()
    let full = CGRect(x: 0, y: 0, width: 960, height: 540)
    try stream.send(120, rect: full, contentScale: 0.75)
    let first = await pictures.next()!!
    await stream.sendAudio(96_000, type: .microphone)
    await stream.sendAudio(96_017)
    let large = await sizes.next()!
    precondition(large == CGSize(width: 2560, height: 1440))
    stream.finishResize()
    try stream.send(121, .suspended)
    let paused = await state.next()
    precondition(paused?.state == "paused")
    await stream.sendAudio(120_000)
    try stream.send(
      180, size: large, rect: CGRect(x: 0, y: 0, width: 1280, height: 720), contentScale: 1)
    let next = await pictures.next()!!
    precondition(first.texture.width == 1920 && next.texture.width == 2560)
    await stream.sendAudio(144_017)
    let running = await state.next()
    precondition(running?.state == "running" && running?.skipped == 0)
    module.destroy()
    let stopped = await state.next()
    precondition(stopped?.state == "ended" && stopped?.reason == "stopped" && stream.stopped)
    await stream.sendAudio(155_000)
    let times = receivedAudio.withLock { $0 }
    let offset = CMTime(value: 17, timescale: 48_000)
    precondition(
      times == [
        first.captureTime + offset, CMTime(value: 5, timescale: 2), next.captureTime + offset,
      ])
  }
}
