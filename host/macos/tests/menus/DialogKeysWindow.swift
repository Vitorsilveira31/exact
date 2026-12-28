extension ExactMacAppDelegate {
  @MainActor func exerciseWindow() {
    applicationDidFinishLaunching(Notification(name: NSApplication.didFinishLaunchingNotification))
    guard let window, let host = sessionView else { fatalError("missing window") }
    defer { window.orderOut(nil) }
    let keys = DialogKeys(host)
    window.becomeKey()
    keys.expect("the page", "p")
    // AppKit shows no popover over a window that is not on the screen, so this one is a card.
    keys.open("tip")
    keys.expect("a popover", "t") { keys.open("tip") }
    keys.open("tip")
    keys.expect("the page behind a popover", "b", key: "j")
    keys.close("tip")
    keys.expect("the page again", "p")
    window.resignKey()

    keys.useWindows()
    keys.open("dialog")
    keys.expect("a dialog", "d")
    keys.expect("a dialog", "l", "\u{f702}", .option)
    keys.expect("the page behind the dialog", "", key: "j")
    keys.expect("the page's menu item", "", key: "u")
    keys.expect("a disabled button", "", key: "o")

    keys.open("second")
    keys.expect("the dialog in front, while its field has the focus", "s", plain: "")
    keys.expect("a key that edits the field", "", key: "a")
    keys.open("more")
    let second = keys.window(of: "second")!
    // A popover without a focus of its own leaves the typing to the field of the window behind it.
    let field = second.firstResponder as! NSTextView
    let typed = field.string
    keys.expect("a popover over a field that has the focus", "v", plain: "")
    keys.check(field.string == typed + "k", "The field has \(field.string)")
    keys.open("more")
    keys.expect("the field behind the popover", "v", plain: "", in: second)
    keys.open("more")
    keys.expect("a key that edits the field behind the popover", "", key: "a", in: second)
    second.makeFirstResponder(nil)
    keys.expect("the popover", "v") { keys.open("more") }
    keys.open("more")
    keys.expect("the popover before the dialog behind it", "v", in: second) { keys.open("more") }
    keys.open("more")
    keys.expect("the other keys behind the popover", "e", key: "a", in: second)
    // Only the `keydown` of the dialog in front hears it.
    keys.expect("the dialog behind both", "[ArrowLeft]", "\u{f702}", .option, in: second)
    keys.close("more")
    keys.expect("the dialog in front, without a focus", "s")
    keys.expect("the same key without a focus", "e", key: "a")
    keys.expect("the dialog's own keydown", "[j]", "j", [])
    keys.close("second")
    keys.expect("the first dialog again", "d")
    keys.send("\u{1b}", [])
    keys.expectClosed("dialog", "Escape")

    keys.open("alert")
    keys.expect("an alert", "a") { keys.open("alert") }
    keys.expectClosed("alert", "A key of an alert's button")
    keys.finish()
  }
}
