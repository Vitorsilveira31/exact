extension ExactGestureBridge.Sample {
  fileprivate var motionTransform: MotionRestTransform {
    MotionRestTransform(offset: offset, scale: CGPoint(x: scale, y: scale), angle: angle)
  }
}

@MainActor func gestureMotionTarget(_ view: SessionView, _ id: UInt32) -> MotionRestTransform? {
  guard let row: ExactSceneGesture = view.snapshot?.row(id, .gesture), row.target_depth == 0 else {
    return nil
  }
  return MotionRestTransform(
    offset: CGPoint(x: CGFloat(row.tx), y: CGFloat(row.ty)),
    scale: CGPoint(x: CGFloat(row.scale), y: CGFloat(row.scale)), angle: CGFloat(row.rotate))
}

@MainActor func gestureMotionPose(_ view: SessionView, _ id: UInt32) -> (
  transform: MotionRestTransform, alpha: CGFloat
)? {
  guard let pose = GestureSessionHost.sample(in: view, for: id) else { return nil }
  return (pose.motionTransform, pose.alpha)
}

@MainActor func gestureDragOffset(_ view: SessionView, _ id: UInt32) -> CGPoint {
  if let pose = gestureMotionPose(view, id) { return pose.transform.offset }
  if let target = gestureMotionTarget(view, id) { return target.offset }
  // Several handles can move one photo. Read its translation only while a handle owns it.
  guard let photo = GestureSessionHost.photo(in: view, for: id) else { return .zero }
  return CGPoint(x: photo.transform.tx, y: photo.transform.ty)
}

@MainActor func gestureMotionVisual(
  _ view: SessionView?, _ node: UInt64, _ pose: ExactGestureBridge.Sample
) -> (CATransform3D, CGFloat)? {
  guard let view, let id = UInt32(exactly: node) else { return nil }
  return MotionHost.attached(to: view)?.gestureVisual(
    for: id, rest: pose.motionTransform, alpha: pose.alpha)
}
