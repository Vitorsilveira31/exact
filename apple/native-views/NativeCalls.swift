import Foundation

import struct ExactModules.CallContext
import enum ExactModules.ModuleCallError

extension ExactSDKHost: ModuleServiceLifetime {}

extension _ExactUnsafeInteger {
  fileprivate var reply: Data { Data("unsafeInteger\0\(message)".utf8) }
}

@MainActor func activateNativeModules(_ view: SessionView) {
  view.pumpAppModules(activated: true)
}

extension SessionView {
  @MainActor func pumpAppModules(activated: Bool = false) {
    guard let session else { return }
    startAppModules { _ = AppModuleHost.owned(by: self).module($0) }
    exact_app_modules_take(
      session, Unmanaged.passUnretained(self).toOpaque(), activated,
      {
        raw, ticket, sessionID, generation, owner, gesture, node, mount, name, size, bytes, length
        in
        guard let raw, let name, let bytes else { return }
        let target = String(decoding: UnsafeBufferPointer(start: name, count: size), as: UTF8.self)
        let arguments = Data(bytes: bytes, count: length)
        let view = Unmanaged<SessionView>.fromOpaque(raw).takeUnretainedValue()
        MainActor.assumeIsolated {
          #if os(macOS)
            let foreground = view.window != nil
          #else
            var window = view.window
            if gesture && window == nil {
              window = view.views[node]?.window
              #if NAVIGATION
                window = window ?? view.modals.presentedWindow
              #endif
            }
            let foreground = window?.windowScene?.activationState == .foregroundActive
          #endif
          let context = CallContext(
            sessionId: sessionID, generation: generation, owner: owner, requestId: ticket,
            origin: gesture ? .userGesture : .app, userActivation: gesture,
            foreground: foreground)
          view.startNativeRequest(context, target, arguments, node, mount)
        }
      },
      { raw, ticket in
        guard let raw else { return }
        let view = Unmanaged<SessionView>.fromOpaque(raw).takeUnretainedValue()
        MainActor.assumeIsolated {
          if let host = AppModuleHost.attached(to: view) {
            host.requests.removeValue(forKey: ticket)?.cancel()
            Task { @MainActor [weak host] in host?.services?.retire(ticket) }
          }
        }
      })
  }

  @MainActor private func startNativeRequest(
    _ context: CallContext, _ target: String, _ arguments: Data, _ node: UInt32, _ mount: UInt32
  ) {
    guard let session else { return }
    let host = AppModuleHost.owned(by: self)
    let id = context.requestId
    if let (tag, command) = appModuleCommand(target) {
      var args = (try? JSONSerialization.jsonObject(with: arguments) as? [String: Any]) ?? [:]
      let identifier = args.removeValue(forKey: "target") as? String ?? ""
      host.commands.append(
        (id, host.capture(tag: tag, id: identifier, command: command, args: args)))
      return
    }
    let services = host.services as? ExactSDKHost ?? ExactSDKHost(anchor: self)
    host.services = services
    let live: () -> Bool = { [weak self, weak host] in
      guard let self, let host, self.session == session, AppModuleHost.attached(to: self) === host
      else { return false }
      return exact_app_modules_live(session, id)
    }
    #if os(macOS)
      let define = { [weak self] term in
        self.map { macDefine($0, term, node, mount) } ?? false
      }
      services.begin(context, define: define, live: live)
    #else
      let resolve = context.userActivation ? presentationOrigin(node, mount) : nil
      let wait = context.userActivation ? dialogWait(self) : nil
      services.begin(context, wait: wait, resolve: resolve, live: live)
    #endif
    host.requests[id] = Task { @MainActor [weak self, weak host] in
      defer { services.retire(id) }
      guard let host, !Task.isCancelled else { return }
      // The engine may have retired a scheduled call before its cancellation
      // reaches this actor. Check again before starting any provider work.
      guard live() else {
        host.requests.removeValue(forKey: id)
        return
      }
      let success: Bool
      let result: Data
      do {
        result = try await invokeAppModule(host, target, context, arguments) {
          [weak self] sample in
          guard let self, !Task.isCancelled, live() else { return false }
          var needsTake = false
          let accepted = sample.withUnsafeBytes { bytes in
            exact_app_modules_publish(
              session, id, bytes.bindMemory(to: UInt8.self).baseAddress, bytes.count, &needsTake)
          }
          if needsTake { self.take() }
          return accepted
        }
        success = true
      } catch {
        success = false
        host.noteRefusal(session, context, target, error, live: live)
        // Only the adapter can supply a public message. Provider errors carry a category at most.
        switch error {
        case let refusal as _ExactUnsafeInteger:
          result = refusal.reply
        case ModuleCallError.busy: result = Data("busy".utf8)
        case ModuleCallError.invalidArgument: result = Data("invalidArgument".utf8)
        case ModuleCallError.permissionDenied: result = Data("PermissionDenied".utf8)
        case ModuleCallError.cancelled: result = Data("Cancelled".utf8)
        // Photos and media also use custom PermissionDenied and Cancelled codes.
        case ModuleCallError.custom(let code, _)
        where !code.utf8.contains(0) && code != "busy" && code != "invalidArgument":
          result = Data(code.utf8)
        default: result = Data()
        }
      }
      guard !Task.isCancelled, let self, self.session == session,
        AppModuleHost.attached(to: self) === host,
        host.requests.removeValue(forKey: id) != nil
      else { return }
      #if !os(macOS)
        guard services.ownsPresentation(id) else {
          if exact_app_modules_retire(session, id) { self.take() }
          return
        }
      #endif
      let accepted = result.withUnsafeBytes { bytes in
        exact_app_modules_reply(
          session, id, success, bytes.bindMemory(to: UInt8.self).baseAddress, bytes.count)
      }
      if accepted { self.take() }
    }
  }
}

@MainActor
func completeModuleCommands(_ view: SessionView, _ accepted: Bool, through: UInt64 = .max) {
  guard let host = AppModuleHost.attached(to: view) else { return }
  host.applied(accepted)
  guard let session = view.session else { return }
  var changed = false
  #if !os(macOS)
    if accepted, let services = host.services as? ExactSDKHost,
      let id = services.retireDetachedPresentation()
    {
      host.requests.removeValue(forKey: id)?.cancel()
      changed = exact_app_modules_retire(session, id)
    }
  #endif
  guard changed || !host.commands.isEmpty else { return }
  let commands = host.commands
  host.commands.removeAll()
  for (ticket, apply) in commands {
    guard exact_app_modules_live(session, ticket) else { continue }
    if ticket > through {
      host.commands.append((ticket, apply))
      continue
    }
    let success: Bool
    let body: Data
    do {
      let answer = accepted ? try apply() : nil
      success = answer != nil
      body = answer ?? Data("targetGone\0".utf8)
    } catch {
      success = false
      body = (error as? _ExactUnsafeInteger)?.reply ?? Data()
    }
    guard view.session == session, AppModuleHost.attached(to: view) === host else { return }
    let delivered = body.withUnsafeBytes { bytes in
      exact_app_modules_reply(
        session, ticket, success, bytes.bindMemory(to: UInt8.self).baseAddress, bytes.count)
    }
    if delivered { changed = true }
  }
  if changed {
    DispatchQueue.main.async { [weak view] in view?.take() }
  }
}
