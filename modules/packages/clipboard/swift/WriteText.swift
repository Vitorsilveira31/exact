import ExactModules

extension ExactClipboardModule {
  /// The host writes a text without options itself.
  func writeText(context call: CallContext, args: ExactClipboard_WriteTextArgs) async throws {
    try exactClipboardCheckSize(args.text)
    try write(
      [.utf8PlainText: args.text], for: call, expiresIn: args.expiresIn, localOnly: args.localOnly)
  }
}
