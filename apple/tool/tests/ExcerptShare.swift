import LinkPresentation
import UIKit

extension DialogPopoverAnchorMain {
  static func checkClipboardPicture(in host: SessionView, chart: UIView, parent: UIView) {
    let scroll = UIScrollView(frame: CGRect(x: 0, y: 0, width: 100, height: 32))
    parent.addSubview(scroll)
    chart.frame.origin = .zero
    scroll.addSubview(chart)
    scroll.contentSize = chart.bounds.size
    let png = host.clipboardPNG(78).flatMap { UIImage(data: $0) }
    let scale = chart.traitCollection.displayScale
    check(png?.size == CGSize(width: 150 * scale, height: 64 * scale), "copy the entire chart")
    scroll.isHidden = true
    check(host.clipboardPNG(78) == nil, "refuse a hidden chart")
    chart.removeFromSuperview()
    check(host.clipboardPNG(78) == nil, "refuse a detached chart")
  }

  /// Reads both versions of a shared excerpt back from the items of its sheet.
  static func checkExcerpt(in host: SessionView) {
    var decoder = AppleShareDecoder()
    let words = [(12, "日本"), (83, "<b>日本</b>"), (13, "https://example.org/")]
    _ = decoder.read(53, 0)
    for (kind, text) in words {
      for scalar in text.unicodeScalars { _ = decoder.read(UInt32(kind), scalar.value) }
    }
    let quote = decoder.read(15, 1)!
    check(quote.activity(in: host) != nil, "present an excerpt")
    let link = URL(string: "https://example.org/")!
    check(quote.excerpt.sheet([link], "Article") == nil, "a link alone keeps its preview")
    let shared = quote.excerpt.configuration(quote.initialItems()!, "Article")
    let providers = shared.itemProvidersForActivityItemsConfiguration
    check(
      providers.count == 2 && shared.metadataProvider?(.title) as? String == "Article",
      "one excerpt, its link and their title")
    for (type, text) in [
      ("public.html", "<meta charset=\"utf-8\"><b>日本</b>"), ("public.utf8-plain-text", "日本"),
    ] {
      var version: String?
      providers[0].loadDataRepresentation(forTypeIdentifier: type) { data, _ in
        let read = data.flatMap { String(data: $0, encoding: .utf8) } ?? "unreadable"
        DispatchQueue.main.async { version = read }
      }
      let deadline = Date().addingTimeInterval(10)
      while version == nil && Date() < deadline {
        RunLoop.main.run(until: Date().addingTimeInterval(0.01))
      }
      check(version == text, "\(type) read \(version ?? "nothing")")
    }
  }

  /// The sheet shows the chart, and a receiver gets the report alone.
  static func checkPreview(in host: SessionView, report: UIView) {
    let chart = UIView(frame: CGRect(x: 300, y: 20, width: 48, height: 48))
    chart.backgroundColor = .blue
    host.addSubview(report)
    host.addSubview(chart)
    host.views[78] = report
    host.views[80] = chart
    defer {
      host.views[80] = nil
      chart.removeFromSuperview()
      report.removeFromSuperview()
    }
    func request(_ words: [(UInt32, UInt32)]) -> AppleShareDecoder.Request {
      var decoder = AppleShareDecoder()
      for (kind, argument) in words { _ = decoder.read(kind, argument) }
      return decoder.read(15, 1)!
    }
    func shown(_ metadata: LPLinkMetadata?) -> CGSize? {
      var image: UIImage?
      var done = false
      _ = metadata?.imageProvider?.loadObject(ofClass: UIImage.self) { read, _ in
        let read = read as? UIImage
        DispatchQueue.main.async { (image, done) = (read, true) }
      }
      let deadline = Date().addingTimeInterval(10)
      while metadata?.imageProvider != nil && !done && Date() < deadline {
        RunLoop.main.run(mode: .default, before: Date().addingTimeInterval(0.05))
      }
      return image.map {
        CGSize(width: $0.size.width * $0.scale, height: $0.size.height * $0.scale)
      }
    }
    let scale = host.traitCollection.displayScale
    for (preview, square) in [([(UInt32(105), UInt32(80))], true), ([], false)] {
      let sheet = request([(53, 0), (11, 0x57), (14, 78)] + preview).activity(in: host)!.1
      let items = sheet.value(forKey: "activityItems") as! [UIActivityItemSource]
      check(items.count == 1, "the preview became an attachment")
      let sent = items[0].activityViewController(sheet, itemForActivityType: .saveToCameraRoll)
      check((sent as? UIImage)?.size == report.bounds.size, "a receiver gets the report")
      let metadata = items[0].activityViewControllerLinkMetadata?(sheet)
      let size = shown(metadata)!
      check(metadata?.title == "W" && (size.width == size.height) == square, "sheet shows \(size)")
    }
    let rich = request([(53, 0), (12, 0x57), (83, 0x57), (105, 80)])
    let configuration = rich.excerpt.configuration(
      rich.initialItems()!, "Week", renderSharePicture(chart))
    let metadata = configuration.metadataProvider?(.linkPresentationMetadata) as? LPLinkMetadata
    check(
      configuration.itemProvidersForActivityItemsConfiguration.count == 1
        && shown(metadata) == CGSize(width: 48 * scale, height: 48 * scale),
      "an excerpt keeps its preview")
    chart.isHidden = true
    check(
      request([(53, 0), (14, 78), (105, 80)]).activity(in: host) == nil,
      "a hidden preview refuses the entire request")
  }
}
