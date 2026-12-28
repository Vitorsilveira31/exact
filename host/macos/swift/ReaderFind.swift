import AppKit
import WebKit

/// A reader with the system Find bar above its document (`openFind`, LLP 1253.002 D7).
/// AppKit searches the text that an isolated world reads, so the document needs no script.
@MainActor
class FindReader: ExactWebViewReader, @MainActor NSTextFinderBarContainer,
  @MainActor NSTextFinderClient
{
  /// One for each document, since it keeps its last match.
  private var finder = NSTextFinder()
  private let world = WKContentWorld.world(name: "exact.webview.find")
  private var opening: Task<Void, Never>?
  private var text = ""
  private var selection = NSRange(location: 0, length: 0)

  override func openFind() {
    guard opening == nil else { return }
    opening = Task { [weak self] in
      defer { if !Task.isCancelled { self?.opening = nil } }
      // The action that opens Find can show the document too.
      while self?.isLoading == true {
        do { try await Task.sleep(nanoseconds: 20_000_000) } catch { return }
      }
      guard let self, let content else { return }
      let read = try? await content.callAsyncJavaScript(
        Self.read, arguments: [:], in: nil, contentWorld: world)
      guard !Task.isCancelled, let read = read as? [Any], let text = read[0] as? String,
        let start = read[1] as? Int,
        let matched = read[2] as? Bool
      else { return }
      finder.client = self
      finder.findBarContainer = self
      finder.isIncrementalSearchingEnabled = true
      finder.noteClientStringWillChange()
      // Go on from the match that is still selected, or from the visible part.
      if !matched || text != self.text { selection = NSRange(location: start, length: 0) }
      self.text = text
      finder.performAction(.showFindInterface)
      // WebKit drops the selection when the focus moves to the bar.
      show(selection)
    }
  }

  override func detach() {
    opening?.cancel()
    opening = nil
    isFindBarVisible = false
    finder = NSTextFinder()
    text = ""
    selection = NSRange(location: 0, length: 0)
    super.detach()
  }

  /// The system's own keys, while the document or its Find bar has the focus.
  override func performKeyEquivalent(with event: NSEvent) -> Bool {
    let keys = event.modifierFlags.intersection([.command, .shift, .option, .control])
    guard let focus = window?.firstResponder as? NSView, focus.isDescendant(of: self),
      keys == .command || keys == [.command, .shift]
    else { return super.performKeyEquivalent(with: event) }
    switch (event.charactersIgnoringModifiers?.lowercased(), keys == .command) {
    case ("f", true): openFind()
    case ("g", let next) where !text.isEmpty:
      finder.performAction(next ? .nextMatch : .previousMatch)
    default: return super.performKeyEquivalent(with: event)
    }
    return true
  }

  // MARK: The bar

  var findBarView: NSView? { didSet { oldValue?.removeFromSuperview() } }

  var isFindBarVisible = false {
    didSet {
      guard isFindBarVisible != oldValue, let findBarView else { return }
      if isFindBarVisible {
        addSubview(findBarView)
      } else {
        findBarView.removeFromSuperview()
        if let content { window?.makeFirstResponder(content) }
      }
      findBarViewDidChangeHeight()
    }
  }

  func findBarViewDidChangeHeight() {
    header = isFindBarVisible ? findBarView?.frame.height ?? 0 : 0
  }

  func contentView() -> NSView? { content }

  override func layout() {
    super.layout()
    guard isFindBarVisible, let findBarView else { return }
    findBarView.frame = NSRect(
      x: 0, y: bounds.maxY - safeAreaInsets.top - header, width: bounds.width, height: header)
  }

  // MARK: The text

  var string: String { text }
  let isSelectable = true
  let isEditable = false
  let allowsMultipleSelection = false
  var firstSelectedRange: NSRange { selection }
  var selectedRanges: [NSValue] {
    get { [NSValue(range: selection)] }
    set { if let range = newValue.first?.rangeValue { show(range) } }
  }
  func scrollRangeToVisible(_ range: NSRange) { show(range) }

  private func show(_ range: NSRange) {
    selection = range
    guard range.length > 0, let content else { return }
    content.callAsyncJavaScript(
      Self.show, arguments: ["from": range.location, "to": range.upperBound], in: nil, in: world
    ) { [weak content] result in
      // A reader as high as its document scrolls with the page around it.
      guard let content, case .success(let value) = result, let y = value as? Double else { return }
      content.scrollToVisible(NSRect(x: 0, y: y, width: 1, height: 40))
    }
  }

  /// The text as it shows, where its visible part begins, and whether that part has a selection.
  /// `exactFind` keeps the place of each piece of text for `show`.
  private static let read = """
    const pieces = [];
    let text = "";
    const gaps = /[\\t\\n\\f\\r ]+|[\\u00ad\\u200b\\u2060]+/g;
    const plain = gap => gap[0] > " " ? "" : " ";
    const walk = (parent, visible) => {
      for (const node of parent.childNodes) {
        if (node.nodeType === Node.TEXT_NODE && visible) {
          // One space shows where an element ends with one and the next begins with one.
          const shown = node.data.replace(gaps, plain);
          const lead = shown[0] === " " && !/[^ \\n]$/.test(text) ? 1 : 0;
          pieces.push([text.length - lead, node]);
          text += shown.slice(lead);
        } else if (node.nodeType === Node.ELEMENT_NODE) {
          const style = getComputedStyle(node);
          if (style.display === "none" || node.matches("textarea, select")) continue;
          if (parent.matches("details:not([open])") && node !== parent.querySelector("summary")) continue;
          const apart = !/^(inline|contents|ruby)/.test(style.display) || node.localName === "br";
          if (apart) text += "\\n";
          walk(node, style.visibility === "visible");
          if (apart) text += "\\n";
        }
      }
    };
    walk(document.documentElement, true);
    globalThis.exactFind = { pieces, gaps, plain };
    const range = document.createRange();
    const first = pieces.find(([, node]) => {
      range.selectNodeContents(node);
      return range.getBoundingClientRect().bottom > 0;
    });
    const chosen = getSelection();
    const box = chosen.isCollapsed ? null : chosen.getRangeAt(0).getBoundingClientRect();
    return [text, first ? first[0] : 0, !!box && box.bottom > 0 && box.top < innerHeight];
    """

  private static let show = """
    const { pieces, gaps, plain } = globalThis.exactFind;
    const place = (offset, piece) => {
      const [start, node] = piece;
      let count = offset - start, raw = 0;
      for (const gap of node.data.matchAll(gaps)) {
        if (count <= gap.index - raw) break;
        count -= gap.index - raw + plain(gap[0]).length;
        raw = gap.index + gap[0].length;
      }
      return [node, Math.min(raw + count, node.data.length)];
    };
    const start = place(from, pieces.findLast(piece => piece[0] <= from));
    const end = place(to, pieces.findLast(piece => piece[0] < to));
    getSelection().setBaseAndExtent(...start, ...end);
    // A match can be inside a box that scrolls by itself.
    start[0].parentElement.scrollIntoView({ block: "nearest", behavior: "instant" });
    const range = getSelection().getRangeAt(0);
    let box = range.getBoundingClientRect();
    if (box.top < 0 || box.bottom > innerHeight || box.left < 0 || box.right > innerWidth) {
      scrollBy({
        top: box.top - (innerHeight - box.height) / 2,
        left: Math.min(0, box.left) || Math.max(0, box.right - innerWidth), behavior: "instant",
      });
      box = range.getBoundingClientRect();
    }
    return box.top;
    """
}
