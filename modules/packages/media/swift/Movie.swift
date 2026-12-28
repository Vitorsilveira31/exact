@preconcurrency import AVFoundation
import ExactModules

private let invalidTake = ModuleCallError.declaredRefusal(
  reason: "Record again with a live camera and microphone on one clock.")

// Capture timestamps and mute edges are readings of the same session clock.
// Only complete frames inside an enabled interval may reach the encoder.
struct MovieSound {
  private var enabled: CMTime?
  private var intervals: [CMTimeRange] = []
  private var last = CMTime.invalid

  mutating func setMuted(_ muted: Bool, at time: CMTime) throws {
    guard time.isNumeric, !last.isValid || time > last else { throw invalidTake }
    last = time
    if muted, let start = enabled {
      intervals.append(CMTimeRange(start: start, end: time))
      enabled = nil
    } else if !muted && enabled == nil {
      enabled = time
    }
  }

  mutating func filter(_ sample: CMSampleBuffer, at now: CMTime) throws -> CMSampleBuffer {
    let start = sample.presentationTimeStamp
    guard let format = sample.formatDescription,
      let pcm = CMAudioFormatDescriptionGetStreamBasicDescription(format)?.pointee,
      pcm.mFormatID == kAudioFormatLinearPCM,
      pcm.mFormatFlags & kAudioFormatFlagIsNonInterleaved == 0,
      pcm.mFormatFlags & (kAudioFormatFlagIsFloat | kAudioFormatFlagIsSignedInteger) != 0,
      let rate = Int32(exactly: pcm.mSampleRate), rate > 0,
      let data = sample.dataBuffer, start.isNumeric, now.isNumeric, last.isNumeric, now >= last,
      data.dataLength == sample.numSamples * Int(pcm.mBytesPerFrame)
    else { throw invalidTake }
    last = now
    let end = start + CMTime(value: Int64(sample.numSamples), timescale: rate)
    guard end.isNumeric, end > start else { throw invalidTake }
    intervals.removeAll { $0.end <= start }
    if let enabled, start >= enabled, end <= now { return sample }

    // Do not modify the capture buffer. Other consumers may still own it.
    let copy = try CMBlockBuffer(length: data.dataLength)
    try copy.fillDataBytes(with: 0)
    var ranges = intervals
    if let enabled { ranges.append(CMTimeRange(start: enabled, end: now)) }
    for range in ranges where range.end > start && range.start < end {
      let lo = (max(start, range.start) - start).convertScale(
        rate, method: .roundTowardPositiveInfinity)
      let hi = (min(end, range.end) - start).convertScale(
        rate, method: .roundTowardNegativeInfinity)
      guard hi > lo else { continue }
      guard lo.value >= 0, hi.value <= sample.numSamples else { throw invalidTake }
      let stride = Int(pcm.mBytesPerFrame)
      let bytes = Int(lo.value) * stride..<Int(hi.value) * stride
      try data[bytes].withContiguousStorage { try copy[bytes].replaceDataBytes(with: $0) }
    }
    var result: CMSampleBuffer?
    guard
      CMAudioSampleBufferCreateReadyWithPacketDescriptions(
        allocator: nil, dataBuffer: copy, formatDescription: format, sampleCount: sample.numSamples,
        presentationTimeStamp: start, packetDescriptions: nil, sampleBufferOut: &result) == noErr,
      let result
    else { throw invalidTake }
    return result
  }
}

// Match the Android recorder's sum of fitness distances for size and rate.
struct MovieMode {
  let width: Int32
  let height: Int32
  let rate: Double
  let distance: Double

  init(
    _ args: ExactMedia_StartVideoRecordingArgs, width: Int32, height: Int32,
    minimum: Double, maximum: Double
  ) {
    self.width = width
    self.height = height
    let fps = args.frameRate ?? 30
    rate = min(max(fps, minimum), maximum)
    let w = args.width.map(Double.init) ?? args.height.map { Double($0) * 4 / 3 } ?? 640
    let h = args.height.map(Double.init) ?? w * 3 / 4
    func cost(_ actual: Double, _ wanted: Double) -> Double {
      abs(actual - wanted) / max(actual, wanted)
    }
    distance = cost(Double(width), max(w, h)) + cost(Double(height), min(w, h)) + cost(rate, fps)
  }
}

// All writes, clock readings and transitions run on the capture delegate queue.
final class MovieWriter {
  let writer: AVAssetWriter
  let video: AVAssetWriterInput
  let audio = AVAssetWriterInput(
    mediaType: .audio,
    outputSettings: [
      AVFormatIDKey: kAudioFormatMPEG4AAC, AVNumberOfChannelsKey: 1, AVSampleRateKey: 48000,
    ])
  var sound = MovieSound()
  private(set) var firstFrame: CMTime?
  private var pictures = 0
  private var sealed: DispatchGroup?

  init(url: URL, width: Int32 = 640, height: Int32 = 480) throws {
    video = AVAssetWriterInput(
      mediaType: .video,
      outputSettings: [
        AVVideoCodecKey: AVVideoCodecType.h264,
        AVVideoWidthKey: width, AVVideoHeightKey: height,
      ])
    writer = try AVAssetWriter(outputURL: url, fileType: .mp4)
    writer.movieTimeScale = 48000
    video.mediaTimeScale = 48000
    writer.movieFragmentInterval = CMTime(seconds: 1, preferredTimescale: 600)
    for input in [video, audio] {
      input.expectsMediaDataInRealTime = true
      guard writer.canAdd(input) else { throw invalidTake }
      writer.add(input)
    }
  }

  func append(
    _ sample: CMSampleBuffer, video isVideo: Bool, at now: CMTime, start: CMTime? = nil
  ) throws {
    let time = sample.presentationTimeStamp
    guard time.isNumeric else { throw invalidTake }
    // Inputs can arrive out of order. Anchor both tracks to the first accepted picture.
    if let firstFrame {
      guard time >= firstFrame else { return }
    } else if !isVideo {
      return
    }
    if writer.status == .unknown && !writer.startWriting() { throw writer.error ?? invalidTake }
    guard writer.status == .writing else { throw writer.error ?? invalidTake }
    let input = isVideo ? video : audio
    guard input.isReadyForMoreMediaData else { return }
    if firstFrame == nil {
      writer.startSession(atSourceTime: start ?? time)
      firstFrame = start ?? time
    }
    guard try input.append(isVideo ? sample : sound.filter(sample, at: now)) else {
      throw writer.error ?? invalidTake
    }
    if isVideo { pictures += 1 }
  }

  func seal(at end: CMTime? = nil) {
    guard sealed == nil, firstFrame != nil, writer.status == .writing else { return }
    if let end { writer.endSession(atSourceTime: end) }
    video.markAsFinished()
    audio.markAsFinished()
    let group = DispatchGroup()
    sealed = group
    group.enter()
    writer.finishWriting { group.leave() }
  }

  func finish(in session: ExactMediaSession) async throws -> RecordingOutput {
    let url = writer.outputURL
    do {
      let path = "app:/tmp/\(url.lastPathComponent)"
      let output = try await finalize(url, path: path)
      try session.publish(url, as: path)
      return output
    } catch {
      if writer.status == .writing { writer.cancelWriting() }
      try? FileManager.default.removeItem(at: url)
      throw error
    }
  }

  private func finalize(_ url: URL, path: String) async throws -> RecordingOutput {
    seal()
    guard let sealed else { throw invalidTake }
    await withCheckedContinuation { done in
      sealed.notify(queue: .global()) { done.resume() }
    }
    guard writer.status == .completed else { throw writer.error ?? invalidTake }
    let asset = AVURLAsset(url: writer.outputURL)
    let tracks = try await asset.load(.tracks)
    guard let a = tracks.first(where: { $0.mediaType == .audio }),
      let v = tracks.first(where: { $0.mediaType == .video }),
      try await a.load(.timeRange).intersection(v.load(.timeRange)).duration > .zero
    else { throw invalidTake }
    let (size, transform, time) = try await v.load(.naturalSize, .preferredTransform, .timeRange)
    let upright = CGRect(origin: .zero, size: size).applying(transform)
    let bytes = try url.resourceValues(forKeys: [.fileSizeKey]).fileSize
    return RecordingOutput(
      durationMs: try await Self.durationMs(asset.load(.duration)),
      fragmentedMp4: ExactMediaSession.topLevelBoxes(of: url).contains("moof"), path: path,
      width: Int64(upright.width.rounded()), height: Int64(upright.height.rounded()),
      frameRate: pictures > 1 ? Double(pictures) / time.duration.seconds : nil,
      size: bytes.map(Int64.init))
  }

  static func durationMs(_ duration: CMTime) throws -> Int64 {
    guard duration.isNumeric, duration > .zero else { throw invalidTake }
    guard duration <= CMTime(value: ExactMediaSession.maxRecordingDurationMs, timescale: 1000)
    else {
      throw ModuleCallError.custom(code: "DurationExceeded", message: "Stop before ten minutes.")
    }
    return duration.convertScale(1000, method: .default).value
  }
}
