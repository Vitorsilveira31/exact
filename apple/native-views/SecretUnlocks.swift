import ExactAppModules
import LocalAuthentication
import Security

private func endSecret(_ raw: UnsafeRawPointer?) {
  guard let raw else { return }
  Unmanaged<LAContext>.fromOpaque(raw).takeRetainedValue().invalidate()
}

extension SessionView: ExactSecretHost {
  func beginSecret(_ name: String) -> ExactSecretPrompt? {
    guard let carrier = IbexCarrierHost.attached(to: self) else { return nil }
    var retired: UnsafeRawPointer?
    defer { endSecret(retired) }
    return carrier.withWorker(start: true) { worker in
      var key = name
      guard
        let raw = key.withUTF8({
          exact_secret_begin(worker.raw, $0.baseAddress, $0.count, &retired)
        })
      else { return nil }
      let control = Unmanaged<SecAccessControl>.fromOpaque(raw).takeRetainedValue()
      return (
        control,
        { [weak carrier, weak worker] context in
          var retired: UnsafeRawPointer?
          defer { endSecret(retired) }
          return carrier?.withWorker { current in
            guard current === worker else { return false }
            let retained = context.map { UnsafeRawPointer(Unmanaged.passRetained($0).toOpaque()) }
            var key = name
            return key.withUTF8 {
              exact_secret_set(current.raw, $0.baseAddress, $0.count, retained, endSecret, &retired)
            }
          } ?? false
        }
      )
    }
  }
}
