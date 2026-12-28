import UIKit

@MainActor
final class FieldSuggestions: UITableView, UITableViewDelegate, UITableViewDataSource {
  static let key = unsafeBitCast(FieldSuggestions.self, to: UnsafeRawPointer.self)
  weak var field: UITextField?
  weak var host: SessionView?
  private weak var owner: UIViewController?
  private var commands = [UIKeyCommand]()
  private var rows = [FieldSuggestion]()
  private var node: UInt32 = 0
  private var generation: UInt32 = 0
  private var observer: CFRunLoopObserver?
  private var draft = ""
  private var dismissed: String?

  func close() {
    observer.map(CFRunLoopObserverInvalidate)
    observer = nil
    for command in commands { owner?.removeKeyCommand(command) }
    commands = []
    removeFromSuperview()
    rows = []
  }

  func refresh() {
    guard let field, let window = field.window, field.isFirstResponder,
      field.markedTextRange == nil, let host, host.textInputPermitsEdit(field),
      let id = UInt32(exactly: field.tag), host.views[id] === field,
      let scene = host.snapshot, let current = scene.node(id)
    else { return close() }
    let text = field.text ?? ""
    if node != id || generation != current.generation {
      close()
      node = id
      generation = current.generation
      dismissed = nil
    }
    if dismissed == text { return }
    dismissed = nil
    let next = scene.choices(for: id, draft: text)
    guard !next.isEmpty else { return close() }
    if next != rows || text != draft || self.window !== window {
      close()
      rows = next
      draft = text
      rowHeight = 56
      dataSource = self
      delegate = self
      layer.cornerRadius = 10
      reloadData()
      window.addSubview(self)
      position()
      // A mark can start without an edit. Check before UIKit waits for the next key.
      observer = CFRunLoopObserverCreateWithHandler(
        nil, CFRunLoopActivity.beforeWaiting.rawValue, true, 0
      ) { [weak self] _, _ in self?.position() }
      CFRunLoopAddObserver(CFRunLoopGetMain(), observer, .commonModes)
      owner =
        sequence(first: field as UIResponder, next: { $0.next }).compactMap {
          $0 as? UIViewController
        }.first
      for input in [
        UIKeyCommand.inputDownArrow, UIKeyCommand.inputUpArrow, UIKeyCommand.inputEscape,
      ] {
        install(input)
      }
    }
  }

  private func position() {
    guard let field, let window, field.window === window, field.isFirstResponder,
      host?.views[node] === field, field.markedTextRange == nil
    else { return close() }
    let rect = field.convert(field.bounds, to: window)
    let top = window.safeAreaLayoutGuide.layoutFrame.minY
    let keyboard = window.keyboardLayoutGuide.layoutFrame
    let bottom = keyboard == .zero ? window.bounds.maxY : keyboard.minY
    position(rect, top: top, bottom: bottom)
  }

  func position(_ rect: CGRect, top: CGFloat, bottom: CGFloat) {
    let above = min(rect.minY, bottom) - top
    let below = bottom - max(top, rect.maxY)
    let height = min(CGFloat(min(4, rows.count)) * rowHeight, max(0, above, below))
    let y = below >= above ? max(top, rect.maxY) : min(rect.minY, bottom) - height
    let next = CGRect(x: rect.minX, y: y, width: rect.width, height: height)
    if frame != next { frame = next }
  }

  private func install(_ input: String) {
    let command = UIKeyCommand(
      input: input, modifierFlags: [], action: #selector(UITextField.chooseSuggestion))
    command.wantsPriorityOverSystemBehavior = true
    owner?.addKeyCommand(command)
    commands.append(command)
  }

  func handle(_ input: String) {
    guard field?.markedTextRange == nil, !rows.isEmpty else { return }
    if input == UIKeyCommand.inputEscape {
      dismissed = draft
      return close()
    }
    if input == "\r" {
      if let path = indexPathForSelectedRow { complete(path) }
      return
    }
    let down = input == UIKeyCommand.inputDownArrow
    let current = indexPathForSelectedRow?.row
    let row = down ? min(rows.count - 1, (current ?? -1) + 1) : max(0, (current ?? rows.count) - 1)
    selectRow(at: IndexPath(row: row, section: 0), animated: false, scrollPosition: .middle)
    if current == nil && indexPathForSelectedRow != nil { install("\r") }
  }

  func tableView(_ table: UITableView, numberOfRowsInSection section: Int) -> Int { rows.count }

  func tableView(_ table: UITableView, cellForRowAt path: IndexPath) -> UITableViewCell {
    let row = rows[path.row]
    let cell =
      table.dequeueReusableCell(withIdentifier: "choice")
      ?? UITableViewCell(style: .subtitle, reuseIdentifier: "choice")
    cell.textLabel?.text = row.label
    cell.detailTextLabel?.text = row.subtitle
    return cell
  }

  func tableView(_ table: UITableView, didSelectRowAt path: IndexPath) { complete(path) }

  private func complete(_ path: IndexPath) {
    defer { close() }
    guard rows.indices.contains(path.row), let field, field.isFirstResponder,
      field.markedTextRange == nil, (field.text ?? "") == draft, let host,
      field.tag == Int(node), host.views[node] === field, let scene = host.snapshot,
      scene.node(node)?.generation == generation, scene.choices(for: node, draft: draft) == rows
    else { return }
    let value = rows[path.row].value
    let range = NSRange(location: 0, length: draft.utf16.count)
    guard host.textInputPermitsEdit(field, replacing: (range, value)) else { return }
    dismissed = value
    field.text = value
    host.suggestionChanged(field)
    if !completeSearchSuggestion(field) { host.edit(field) }
  }
}

extension UITextField {
  fileprivate var suggestionsTable: FieldSuggestions? {
    objc_getAssociatedObject(self, FieldSuggestions.key) as? FieldSuggestions
  }
  @objc fileprivate func chooseSuggestion(_ command: UIKeyCommand) {
    if let input = command.input { suggestionsTable?.handle(input) }
  }
}

@MainActor func watchSuggestions(_ host: SessionView, _ field: UITextField) {
  field.addTarget(
    host, action: #selector(SessionView.showChoices), for: [.editingDidBegin, .editingChanged])
  field.addTarget(host, action: #selector(SessionView.endChoices), for: .editingDidEnd)
}

extension SessionView {
  @objc fileprivate func showChoices(_ field: UITextField) {
    guard let id = UInt32(exactly: field.tag), views[id] === field,
      let scene = snapshot, !suggestion(scene, id).isEmpty
    else {
      return
    }
    if field.suggestionsTable == nil { disposeSuggestions(self) }
    let table = field.suggestionsTable ?? FieldSuggestions()
    table.field = field
    table.host = self
    objc_setAssociatedObject(field, FieldSuggestions.key, table, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    objc_setAssociatedObject(self, FieldSuggestions.key, table, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    table.refresh()
  }

  @objc fileprivate func endChoices(_ field: UITextField) {
    retireSuggestions(self, field)
  }

  fileprivate var activeSuggestions: FieldSuggestions? {
    objc_getAssociatedObject(self, FieldSuggestions.key) as? FieldSuggestions
  }
}

@MainActor func refreshSuggestions(_ host: SessionView) {
  host.activeSuggestions?.refresh()
}

@MainActor func disposeSuggestions(_ host: SessionView) {
  guard let table = host.activeSuggestions else { return }
  table.close()
  if let field = table.field {
    objc_setAssociatedObject(field, FieldSuggestions.key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
  }
  objc_setAssociatedObject(host, FieldSuggestions.key, nil, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
}

@MainActor func retireSuggestions(_ host: SessionView, _ field: UITextField) {
  if host.activeSuggestions?.field === field { disposeSuggestions(host) }
}

@inline(__always) private func completeSearchSuggestion<T>(_: T) -> Bool { false }
