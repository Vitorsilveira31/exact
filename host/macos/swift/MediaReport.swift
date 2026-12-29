@MainActor func postMacMedia(
  _ host: SessionView, _ id: UInt32, _ event: SceneNativeEvent, request: UInt64 = 0, _ value: String
) {
  guard !host.retired, let session = host.session, let scene = host.snapshot,
    let node = scene.node(id)
  else { return }
  let target = ExactSceneTarget(
    revision: scene.header.revision, node: id, generation: node.generation)
  if postAppNativeEventWithRequest(session, target, event.rawValue, request, value, scene)
    || !macCoreOffMain
  {
    host.take()
  }
}
