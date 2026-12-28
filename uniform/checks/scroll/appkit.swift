// The list of `list.rs`, written by hand for AppKit as its guidelines have it: a collection
// view that reuses its items, layer-backed, with each picture resampled off the main thread to
// the pixels it covers. `README.md` says what it measures.
import AppKit
import QuartzCore

let window = CGSize(width: 1280, height: 800)
let columns = 5
let cards = 400
let seconds = CommandLine.arguments.count > 1 ? Double(CommandLine.arguments[1])! : 20

func offset(_ t: Double, _ reach: Double) -> Double {
  let fling = (t / 1.2).rounded(.down)
  let part = (1 - exp(-(t - fling * 1.2) / 0.35)) / (1 - exp(-1.2 / 0.35))
  let at = ((fling + part) * 3000).truncatingRemainder(dividingBy: 2 * reach)
  return at > reach ? 2 * reach - at : at
}

struct Card {
  let title: String, price: String, before: String?
  init(_ i: Int) {
    let name = ["Meadow", "Cairn", "Thicket", "Cove", "Harbor", "Juniper", "Slate", "Ember"][i % 8]
    let cloth = ["Twill", "Canvas", "Flannel", "Corduroy", "Wool"][i % 5]
    let long = [" in Weathered Stone and Oat", "", ""][i % 3]
    let price = 60 + i * 37 % 190
    let cents = String(format: "%02d", i * 53 % 100)
    title = "\(name) \(cloth) Jacket \(String(format: "%03d", i))\(long)"
    self.price = "$\(price).\(cents)"
    before = i % 4 == 0 ? "$\(price + 35).\(cents)" : nil
  }
}

func bitmap(_ width: Int, _ height: Int, _ data: UnsafeMutableRawPointer?) -> CGContext {
  CGContext(
    data: data, width: width, height: height, bitsPerComponent: 8, bytesPerRow: width * 4,
    space: CGColorSpace(name: CGColorSpace.sRGB)!,
    bitmapInfo: CGImageAlphaInfo.noneSkipFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue)!
}

let photographs: [CGImage] = (0..<24).map { i in
  let context = bitmap(600, 800, nil)
  let pixels = context.data!.bindMemory(to: UInt32.self, capacity: 600 * 800)
  for y in 0..<800 {
    for x in 0..<600 {
      let ring = (x * x + y * y) / (2000 + i * 300) % 2
      let (red, green, blue) = (x * 255 / 600, y * 255 / 800, i * 10 + ring * 15)
      pixels[y * 600 + x] = UInt32(red << 16 | green << 8 | blue & 255)
    }
  }
  return context.makeImage()!
}

/// The pictures as the cards show them, made off the main thread and kept while near.
final class Pictures {
  private let kept = NSCache<NSNumber, CGImage>()
  private let queue = DispatchQueue(
    label: "pictures", qos: .userInitiated, attributes: .concurrent)
  private var asked = Set<Int>()
  init() { kept.countLimit = 90 }

  func picture(_ i: Int, _ scale: CGFloat, _ done: @escaping (CGImage) -> Void) {
    if let picture = kept.object(forKey: i as NSNumber) { return done(picture) }
    queue.async {
      let size = (Int(232 * scale), Int(309 * scale))
      let context = bitmap(size.0, size.1, nil)
      context.interpolationQuality = .medium
      let height = CGFloat(size.0) * 800 / 600
      context.draw(
        photographs[i % 24],
        in: CGRect(x: 0, y: (CGFloat(size.1) - height) / 2, width: CGFloat(size.0), height: height))
      let picture = context.makeImage()!
      DispatchQueue.main.async {
        self.kept.setObject(picture, forKey: i as NSNumber)
        done(picture)
      }
    }
  }
}
let pictures = Pictures()

func rgb(_ hex: Int) -> NSColor {
  NSColor(
    srgbRed: CGFloat(hex >> 16) / 255, green: CGFloat(hex >> 8 & 255) / 255,
    blue: CGFloat(hex & 255) / 255, alpha: 1)
}

final class Item: NSCollectionViewItem {
  static let id = NSUserInterfaceItemIdentifier("card")
  let photograph = NSView(), titled = NSTextField(wrappingLabelWithString: "")
  let price = NSTextField(labelWithString: "")
  var shown = -1

  override func loadView() {
    view = NSView()
    view.wantsLayer = true
    view.layerContentsRedrawPolicy = .onSetNeedsDisplay
    photograph.wantsLayer = true
    photograph.layerContentsRedrawPolicy = .never
    photograph.layer!.backgroundColor = rgb(0xf4f1ec).cgColor
    photograph.layer!.cornerRadius = 8
    photograph.layer!.masksToBounds = true
    photograph.layer!.isOpaque = false
    titled.font = .systemFont(ofSize: 14)
    titled.textColor = rgb(0x1c1b19)
    titled.maximumNumberOfLines = 2
    titled.isSelectable = false
    for part in [photograph, titled, price] { view.addSubview(part) }
    photograph.frame = CGRect(x: 0, y: 66, width: 232, height: 309)
    titled.frame = CGRect(x: -2, y: 24, width: 236, height: 36)
    price.frame = CGRect(x: -2, y: 0, width: 236, height: 18)
  }

  func show(_ i: Int) {
    shown = i
    let card = Card(i)
    titled.stringValue = card.title
    let text = NSMutableAttributedString(
      string: card.price,
      attributes: [.font: NSFont.systemFont(ofSize: 15, weight: .bold), .foregroundColor: rgb(0x1c1b19)])
    if let before = card.before {
      text.append(NSAttributedString(string: "  "))
      text.append(
        NSAttributedString(
          string: before,
          attributes: [
            .font: NSFont.systemFont(ofSize: 13), .foregroundColor: rgb(0x6e6a63),
            .strikethroughStyle: NSUnderlineStyle.single.rawValue,
          ]))
    }
    price.attributedStringValue = text
    photograph.layer!.contents = nil
    pictures.picture(i, view.window?.backingScaleFactor ?? NSScreen.main!.backingScaleFactor) {
      if self.shown == i { self.photograph.layer!.contents = $0 }
    }
  }
}

func threadTime() -> UInt64 { clock_gettime_nsec_np(CLOCK_THREAD_CPUTIME_ID) }

final class List: NSObject, NSCollectionViewDataSource, NSCollectionViewPrefetching {
  let shown: NSWindow, scroll = NSScrollView(), list = NSCollectionView()
  var opened = CACurrentMediaTime(), begun: Double?, last: Double?, missed = 0.0, frames = 0
  var spent = threadTime(), costs: [Double] = []

  override init() {
    shown = NSWindow(
      contentRect: CGRect(origin: CGPoint(x: 40, y: 40), size: window), styleMask: [.titled],
      backing: .buffered, defer: false)
    super.init()
    let layout = NSCollectionViewFlowLayout()
    layout.itemSize = CGSize(width: 232, height: 375)
    layout.minimumLineSpacing = 24
    layout.minimumInteritemSpacing = 18
    layout.sectionInset = NSEdgeInsets(top: 24, left: 24, bottom: 24, right: 24)
    list.collectionViewLayout = layout
    list.backgroundColors = [.white]
    list.register(Item.self, forItemWithIdentifier: Item.id)
    list.dataSource = self
    list.prefetchDataSource = self
    scroll.documentView = list
    scroll.hasVerticalScroller = false
    scroll.contentView.wantsLayer = true
    scroll.wantsLayer = true
    shown.contentView = scroll
    shown.appearance = NSAppearance(named: .aqua)
    shown.orderFrontRegardless()
    let link = scroll.displayLink(target: self, selector: #selector(frame))
    let rate = Float(shown.screen!.maximumFramesPerSecond)
    link.preferredFrameRateRange = CAFrameRateRange(minimum: rate, maximum: rate, preferred: rate)
    link.add(to: .main, forMode: .common)
  }

  func collectionView(_: NSCollectionView, numberOfItemsInSection _: Int) -> Int { cards }
  func collectionView(_ view: NSCollectionView, itemForRepresentedObjectAt at: IndexPath)
    -> NSCollectionViewItem
  {
    let item = view.makeItem(withIdentifier: Item.id, for: at) as! Item
    item.show(at.item)
    return item
  }
  func collectionView(_: NSCollectionView, prefetchItemsAt paths: [IndexPath]) {
    for path in paths { pictures.picture(path.item, shown.backingScaleFactor) { _ in } }
  }

  /// Writes what the window shows to the file that `PICTURE` names, to be looked at.
  func save(_ path: String) {
    let scale = shown.backingScaleFactor
    let context = bitmap(Int(window.width * scale), Int(window.height * scale), nil)
    context.translateBy(x: 0, y: window.height * scale)
    context.scaleBy(x: scale, y: -scale)
    scroll.layer!.render(in: context)
    let picture = NSBitmapImageRep(cgImage: context.makeImage()!)
    try! picture.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: path))
  }

  @objc func frame(_ link: CADisplayLink) {
    let now = CACurrentMediaTime()
    if begun == nil, now - opened > 2 {
      if let path = ProcessInfo.processInfo.environment["PICTURE"] { save(path) }
      print("start")
      fflush(stdout)
      begun = now
      spent = threadTime()
    }
    guard let begun else { return }
    // What the thread did since the last frame began, its commit included.
    let total = threadTime()
    costs.append(Double(total - spent) / 1e6)
    spent = total
    if let last { missed += max(((link.timestamp - last) / link.duration).rounded() - 1, 0) }
    last = link.timestamp
    frames += 1
    let t = now - begun
    if t >= seconds { finish() }
    let scale = shown.backingScaleFactor
    let reach = Double(list.frame.height - window.height)
    let at = (offset(t, reach) * scale).rounded() / scale
    scroll.contentView.scroll(to: CGPoint(x: 0, y: at))
    scroll.reflectScrolledClipView(scroll.contentView)
  }

  func finish() {
    print("stop")
    costs.sort()
    let at = { (part: Double) in String(format: "%.3f", self.costs[Int(Double(self.costs.count - 1) * part)]) }
    let mean = String(format: "%.3f", costs.reduce(0, +) / Double(costs.count))
    print("frames \(frames) missed \(Int(missed)) skipped 0 thread_ms mean \(mean) median \(at(0.5)) p99 \(at(0.99)) most \(at(1))")
    exit(0)
  }
}

let app = NSApplication.shared
app.setActivationPolicy(.regular)
let shownList = List()
app.run()
