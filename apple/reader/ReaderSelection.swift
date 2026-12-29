import UIKit
import WebKit

extension ExactWebContentView {
  override func buildMenu(with builder: UIMenuBuilder) {
    super.buildMenu(with: builder)
    guard builder.system === UIMenuSystem.context else { return }
    let actions = readerActions()
    if !actions.isEmpty {
      builder.insertChild(UIMenu(options: .displayInline, children: actions), atStartOfMenu: .root)
    }
  }

  func readerActions() -> [UIAction] {
    guard let reader = superview as? ExactWebViewReader,
      let host = sequence(first: reader as UIView, next: { $0.superview }).first(where: {
        $0 is SessionView
      }) as? SessionView,
      let id = host.views.first(where: { $0.value === reader })?.key,
      let scene = host.snapshot, let generation = scene.node(id)?.generation, !scene.inert(id)
    else { return [] }
    return scene.selectionActions(after: id).map { button, _ in
      let title = scene.name(button.node)
      return UIAction(title: title, attributes: scene.runs(button) ? [] : .disabled) {
        [weak self, weak host, weak reader] _ in
        guard let self, reader?.content === self else { return }
        readSelection { [weak self, weak reader, weak host] value in
          guard let self, let reader, reader.content === self, let host,
            host.views[id] === reader, let live = host.snapshot,
            live.node(id)?.generation == generation, !live.inert(id), live.runs(button),
            live.name(button.node) == title,
            live.selectionActions(after: id).contains(where: { $0.button.node == button.node }),
            let target = live.nativeTarget(button.node)
          else { return }
          host.nativeInput(target, .activate, value: value)
        }
      }
    }
  }
}

extension WKWebView {
  func readSelection(_ send: @escaping @MainActor (String) -> Void) {
    callAsyncJavaScript(
      #"""
      const s = getSelection(), body = document.body;
      if (!body || s.rangeCount !== 1 || s.isCollapsed) return;
      const r = s.getRangeAt(0), text = s.toString();
      if (!text || !body.contains(r.commonAncestorContainer)) return;
      // Range counts DOM text, including ruby readings and collapsed spaces.
      const prefix = document.createRange();
      prefix.setStart(body, 0);
      prefix.setEnd(r.startContainer, r.startOffset);
      const start = prefix.toString().length;
      const end = start + r.toString().length;
      if (start === end) return;
      const node = r.startContainer;
      const element = node.nodeType === Node.ELEMENT_NODE ? node : node.parentElement;
      const vertical = getComputedStyle(element).writingMode !== "horizontal-tb";
      const lines = [];
      for (const box of r.getClientRects()) {
        if (!box.width || !box.height) continue;
        const line = lines.at(-1);
        if (line && (vertical
          ? box.left < line.right && box.right > line.left
          : box.top < line.bottom && box.bottom > line.top)) {
          line.left = Math.min(line.left, box.left);
          line.right = Math.max(line.right, box.right);
          line.top = Math.min(line.top, box.top);
          line.bottom = Math.max(line.bottom, box.bottom);
        } else {
          lines.push(box.toJSON());
        }
      }
      const rects = lines.slice(0, 256).flatMap(b =>
        [b.left, b.top, b.right - b.left, b.bottom - b.top]);
      return `selection ${start} ${end} none change ${rects.join(" ")}\n${text}`;
      """#, arguments: [:], in: nil, in: .world(name: "exact.webview.measure")
    ) { result in
      if case .success(let value as String) = result { send(value) }
    }
  }
}
