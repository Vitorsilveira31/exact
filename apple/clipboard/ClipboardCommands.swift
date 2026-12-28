import ExactClipboardAdapter
import ExactClipboardFFI
import ExactModules

#if canImport(UIKit)
  import UIKit
#else
  import AppKit
#endif

@MainActor private let writerKey = unsafeBitCast(ClipboardWriter.self, to: UnsafeRawPointer.self)

@MainActor
func closeClipboardWriter(_ view: SessionView) {
  objc_setAssociatedObject(view, writerKey, nil, .OBJC_ASSOCIATION_ASSIGN)
}

@MainActor
func drainClipboardWrites(_ view: SessionView) {
  #if RESIDENT
    guard argument("--host-socket") == nil else { return }
  #endif
  guard let session = view.session, let header = view.snapshot?.header else { return }
  #if canImport(UIKit)
    // A picture needs the views of the revision that copied it. The take after the pending
    // acknowledgement drains the whole batch, so text keeps its place among the pictures.
    if clipboardPicturesLinked(),
      view.publication.unapplied || view.applyingRevision || view.acknowledgement != nil
    {
      return
    }
    #if NAVIGATION
      // A fullscreen presentation can attach the new page after its revision is acknowledged.
      if clipboardPicturesLinked(),
        let page = view.modals.navigation.values.first(where: { $0.isBeingPresented }),
        let change = page.transitionCoordinator,
        change.animate(
          alongsideTransition: nil,
          completion: { [weak view] _ in
            DispatchQueue.main.async { if let view { drainClipboardWrites(view) } }
          })
      {
        return
      }
    #endif
  #endif
  typealias Writes = [(String?, UInt32, UInt32)]
  var writes: Writes = []
  withUnsafeMutablePointer(to: &writes) { pointer in
    takeClipboardWrites(session, pointer) { context, bytes, count, node, generation in
      guard count <= ExactClipboardSession.maxClipboardBytes else { return }
      let text = bytes.map {
        String(decoding: UnsafeBufferPointer(start: $0, count: count), as: UTF8.self)
      }
      context?.assumingMemoryBound(to: Writes.self).pointee.append((text, node, generation))
    }
  }
  guard !writes.isEmpty else { return }
  let sessionId = UInt64(header.session)
  let generation = UInt64(header.generation)
  let writer: ClipboardWriter
  if let current = objc_getAssociatedObject(view, writerKey) as? ClipboardWriter,
    current.session == sessionId, current.generation == generation
  {
    writer = current
  } else {
    closeClipboardWriter(view)
    writer = ClipboardWriter(session: sessionId, generation: generation) { [weak view] in
      guard let view, view.session != nil, let header = view.snapshot?.header,
        UInt64(header.session) == sessionId, UInt64(header.generation) == generation
      else { return false }
      #if canImport(UIKit)
        return view.clipboardWindow?.windowScene?.activationState == .foregroundActive
      #else
        guard !view.retired, let window = macInputWindow(view) else { return false }
        return NSApp.isActive && window.isVisible && !window.isMiniaturized
      #endif
    }
    objc_setAssociatedObject(view, writerKey, writer, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }
  for (text, node, generation) in writes {
    if let text {
      writer.input.yield(.write(text))
    } else if clipboardPicturesLinked() {
      let mounted: @MainActor @Sendable () -> Bool = { [weak view] in
        guard let view, view.snapshot?.node(node)?.generation == generation else { return false }
        #if canImport(UIKit)
          guard let window = view.clipboardWindow else { return false }
          return view.mountedPictureView(node, in: window) != nil
        #else
          return view.clipboardPictureView(node) != nil
        #endif
      }
      writer.input.yield(
        .image(
          { [weak view] in
            guard mounted() else { return nil }
            return view?.clipboardPNG(node)
          }, mounted))
    }
  }
}

extension SessionView {
  #if canImport(UIKit)
    fileprivate var clipboardWindow: UIWindow? {
      #if NAVIGATION
        window ?? modals.presentedWindow
      #else
        window
      #endif
    }
    @inline(__always) fileprivate func mountedPictureView<T>(_: T, in _: UIWindow) -> UIView? {
      nil
    }
  #else
    @inline(__always) fileprivate func clipboardPictureView<T>(_: T) -> NSView? { nil }
  #endif
  @inline(__always) fileprivate func clipboardPNG<T>(_: T) -> Data? { nil }
}

#if !canImport(UIKit)
  func activateClipboardPopover(_ host: SessionView, _ anchor: NSView) {
    guard macAccessory, host.window?.isVisible == false, anchor is NSStatusBarButton else { return }
    NSApp.activate(ignoringOtherApps: true)
  }

  // Keep the presenting window visible through the adapter's foreground recheck.
  func afterClipboardWrites(_ view: SessionView, _ close: @escaping @MainActor @Sendable () -> Void)
  {
    let deadline = DispatchTime.now() + .seconds(5)
    @MainActor func finish() {
      guard !view.retired, view.session != nil else { return }
      // A worker can publish the write after the press returns, even without a new scene.
      if macCoreOffMain, !macEditsSettled(view, includingModules: false),
        DispatchTime.now() < deadline
      {
        DispatchQueue.main.asyncAfter(deadline: .now() + .milliseconds(8)) { finish() }
        return
      }
      // A hidePopover action runs during acknowledgement, before the usual drain.
      drainClipboardWrites(view)
      guard let writer = objc_getAssociatedObject(view, writerKey) as? ClipboardWriter
      else { return close() }
      writer.input.yield(.close(close))
    }
    MainActor.assumeIsolated { finish() }
  }
#endif

@MainActor
private final class ClipboardWriter {
  let session: UInt64
  let generation: UInt64
  enum Input: Sendable {
    case write(String)
    case image(@MainActor @Sendable () -> Data?, @MainActor @Sendable () -> Bool)
    #if !canImport(UIKit)
      case close(@MainActor @Sendable () -> Void)
    #endif
  }
  let input: AsyncStream<Input>.Continuation
  private let runner: Task<Void, Never>

  init(session: UInt64, generation: UInt64, isCurrent: @escaping @MainActor @Sendable () -> Bool) {
    self.session = session
    self.generation = generation
    let (stream, input) = AsyncStream<Input>.makeStream()
    self.input = input
    runner = Task.detached {
      let door = exact_clipboard_writer_open(session, generation, true)
      defer { if let door { exact_clipboard_writer_close(door) } }
      let adapter = ExactClipboardSession(sessionId: session, canWriteText: isCurrent)
      for await operation in stream {
        guard !Task.isCancelled else { break }
        let perform: () async throws -> Void
        var request: UInt64 = 0
        func context() -> CallContext {
          CallContext(
            sessionId: session, generation: generation, owner: session,
            requestId: request, origin: .app, userActivation: false, foreground: true)
        }
        switch operation {
        case .write(var text):
          guard let door, await isCurrent() else { continue }
          let admitted = text.withUTF8 { bytes in
            exact_clipboard_writer_begin(door, bytes.baseAddress, bytes.count, true, &request)
          }
          guard admitted else { continue }
          perform = { try await adapter.writeText(context: context(), args: .init(text: text)) }
        case .image(let capture, let mounted):
          guard clipboardPicturesLinked(), let door, await isCurrent(), let png = await capture(),
            png.count <= ExactClipboardSession.maxClipboardBytes
          else { continue }
          let admitted = png.withUnsafeBytes { bytes in
            exact_clipboard_writer_begin_png(
              door, bytes.bindMemory(to: UInt8.self).baseAddress, bytes.count, true, &request)
          }
          guard admitted else { continue }
          perform = {
            try await adapter.writePng(
              context: context(), args: .init(png: Array(png)), whileMounted: mounted)
          }
        #if !canImport(UIKit)
          case .close(let close):
            await close()
            continue
        #endif
        }
        guard let door else { continue }
        do {
          try await perform()
          _ = exact_clipboard_writer_finish(door, request, true)
        } catch {
          _ = exact_clipboard_writer_finish(door, request, false)
        }
      }
      await adapter.destroy(sessionId: session)
    }
  }

  deinit {
    input.finish()
    runner.cancel()
  }
}
