@main @MainActor
struct WindowAccentProbe {
  static func main() {
    let window = UIWindow()
    window.tintColor = .purple
    let host = SessionView()
    window.addSubview(host)
    host.mountedRoots = [1]
    func present(_ node: UInt32, _ accent: SceneScopeAccent, _ rgba: UInt32) {
      var scope = ExactSceneColourScope()
      (scope.node, scope.accent) = (node, accent.rawValue)
      (scope.light, scope.dark) = (rgba, rgba)
      host.snapshot!.scopes[node] = scope
      host.presentColourScopes(Revision(scopes: [scope]), mounted: [])
    }
    present(2, .rgba, 0x0000_ffff)
    precondition(window.tintColor == .purple, "An inner scope reached the window")
    let follows = CommandLine.arguments.contains("follows")
    present(1, .rgba, 0xff00_00ff)
    precondition(window.tintColor == (follows ? .red : .purple), "The first accent")
    present(1, .rgba, 0x00ff_00ff)
    precondition(window.tintColor == (follows ? .green : .purple), "The accent after a step")
  }
}
