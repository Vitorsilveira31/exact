import Foundation

// Record types and fields start with a letter, so none can shadow this type
// in a generated binding.
public struct _ExactUnsafeInteger: LocalizedError {
  public let message: String
  public var errorDescription: String? { message }

  @usableFromInline
  init(_ path: [any CodingKey]) {
    var field = ""
    for key in path {
      if key.intValue == nil {
        field += (field.isEmpty ? "" : ".") + key.stringValue
      } else {
        field += "[]"
      }
    }
    let subject = field.isEmpty ? "The module result" : "Field \(field)"
    message =
      "\(subject) contains an integer outside the JavaScript safe integer range. Return a decimal string instead."
  }

  @inlinable
  public static func checked<T>(
    _ value: T, at path: @autoclosure () -> [any CodingKey] = [], _ valid: (T) -> Bool
  ) throws -> T {
    guard valid(value) else { throw Self(path()) }
    return value
  }
}
