import Foundation

func fitTitle(
  width: CGFloat?, scale: CGFloat, text: NSAttributedString?, characters: Bool,
  fit: (CGSize) -> CGSize
) -> CGSize? {
  if let width, !width.isFinite || width < 0 { return nil }
  var limit = width ?? .greatestFiniteMagnitude
  if limit == 0, let text {
    var breaks: CFStringTokenizer?
    let wrap: UInt32 = characters ? 2 : 0
    limit = ceil(CGFloat(fittingWidth(-0.0, text, wrap, &breaks)) * scale) / scale
  }
  let fit = fit(CGSize(width: limit, height: .greatestFiniteMagnitude))
  return CGSize(
    width: min(limit, ceil(fit.width * scale) / scale),
    height: ceil(fit.height * scale) / scale)
}
