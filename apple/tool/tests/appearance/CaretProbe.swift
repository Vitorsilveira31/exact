@main @MainActor
struct CaretProbe {
  static func main() {
    check(UITextField())
    check(UITextView())
  }

  static func check(_ field: UIView) {
    let host = SessionView()
    let scene = host.snapshot!
    host.tintColor = .purple
    host.addSubview(field)
    host.views[2] = field
    var node = ExactSceneNode()
    node.node = 2
    node.kind = SceneKind.field.rawValue
    scene.nodes[2] = node
    scene.childIDs[1] = [2]
    var scope = ExactSceneColourScope()
    scope.node = 1
    scope.caret = SceneScopeCaret.rgba.rawValue
    scope.caret_light = 0xff00_00ff
    scope.caret_dark = scope.caret_light
    scene.scopes[1] = scope
    host.presentColourScopes(Revision(scopes: [scope]), mounted: [])
    precondition(field.tintColor == .red, "Field did not inherit red")

    var automatic = scope
    automatic.caret = SceneScopeCaret.auto.rawValue
    scene.scopes[1] = automatic
    host.presentColourScopes(Revision(scopes: [automatic]), mounted: [])
    precondition(field.tintColor == host.tintColor, "Auto kept the previous caret tint")
    scene.scopes[1] = scope
    host.presentColourScopes(Revision(header: .init(whole: 1), scopes: [scope]), mounted: [])
    precondition(field.tintColor == .red && host.installedColourScopes == [1])

    var next = scope
    next.node = 3
    next.caret_light = 0x0000_ffff
    next.caret_dark = next.caret_light
    scene.scopes[3] = next
    host.presentColourScopes(Revision(scopes: [next]), mounted: [])
    scene.nodes[2] = nil
    scene.childIDs[1] = []
    node.node = 4
    scene.nodes[4] = node
    scene.childIDs[3] = [4]
    let detached = host.detachRecycledViews([(old: 2, new: 4)])
    precondition(field.tintColor == host.tintColor, "Detached field kept the old tint")
    host.adoptRecycledViews(detached)
    host.presentColourScopes(Revision(), mounted: detached.map(\.new))
    precondition(host.views[4] === field && field.tintColor == .blue, "Reused field missed blue")

    scene.scopes.removeAll()
    let clear = Revision(
      removals: [1, 3].map {
        Revision.Removal(table: SceneTable.colourscope.rawValue, key: $0)
      })
    host.presentColourScopes(clear, mounted: [])
    precondition(field.tintColor == host.tintColor, "Field kept tint after removal")
    precondition(!host.needsColourScopes(Revision()), "Orphaned inherited scope")
  }
}
