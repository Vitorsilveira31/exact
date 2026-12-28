import ExactModules
import UniformTypeIdentifiers

extension ExactClipboardModule {
  func writeUrl(context call: CallContext, args: ExactClipboard_WriteUrlArgs) async throws {
    try exactClipboardCheckSize(args.url, args.title)
    guard exactClipboardIsAddress(args.url), let url = URL(string: args.url) else {
      throw ModuleCallError.invalidArgument(field: "url", detail: "Not an absolute address")
    }
    if let title = args.title, !title.isEmpty, let name = UTType("public.url-name") {
      try write(link: url, [name: title, .utf8PlainText: args.url], for: call)
    } else {
      try write(link: url, [.utf8PlainText: args.url], for: call)
    }
  }
}
