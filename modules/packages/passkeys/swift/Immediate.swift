import AuthenticationServices

@MainActor func performImmediately(_ controller: ASAuthorizationController) -> Bool {
  guard #available(iOS 16, macOS 13, *) else { return false }
  controller.performRequests(options: .preferImmediatelyAvailableCredentials)
  return true
}
