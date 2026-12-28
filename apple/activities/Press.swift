import AppIntents

/// What a button of a Live Activity runs. iOS performs it in the app, which it starts in the
/// background when it is closed (LLP 1126.001 WP13). The extension only names it.
struct ExactActivityPress: LiveActivityIntent {
  static let title: LocalizedStringResource = "Press a Button"
  static let isDiscoverable = false

  @Parameter(title: "Kind") var kind: String
  @Parameter(title: "Activity") var activity: String
  @Parameter(title: "Name") var name: String
  @Parameter(title: "Value") var value: String

  init() {}

  init(kind: String, activity: String, name: String, value: String) {
    self.kind = kind
    self.activity = activity
    self.name = name
    self.value = value
  }

  func perform() async throws -> some IntentResult {
    await pressActivity(kind, [activity, name, value])
    return .result()
  }
}
