import Foundation

public struct Book: Codable {
  public let id: String
  public let title: String

  public init(id: String = "", title: String = "No book yet") {
    self.id = id
    self.title = title
  }

  private static func snapshot() -> URL? {
    FileManager.default.containerURL(
      forSecurityApplicationGroupIdentifier: "group.org.example.shelf"
    )?.appendingPathComponent("last.json")
  }

  public func save() throws -> Bool {
    guard let url = Self.snapshot() else { return false }
    try JSONEncoder().encode(self).write(to: url, options: .atomic)
    return true
  }

  public static func last() -> Book {
    guard let url = snapshot(), let data = try? Data(contentsOf: url) else { return Book() }
    return (try? JSONDecoder().decode(Book.self, from: data)) ?? Book()
  }
}
