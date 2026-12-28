extension TextControl {
  override func point(inside point: CGPoint, with event: UIEvent?) -> Bool {
    super.point(inside: point, with: event) && leafClipContains(self, point)
  }
}
