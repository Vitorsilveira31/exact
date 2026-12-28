import Foundation

/// The JSON of any state shape.
indirect enum ActivityJSON: Codable, Hashable, Sendable {
  case null
  case bool(Bool)
  case number(Double)
  case string(String)
  case array([ActivityJSON])
  case object([String: ActivityJSON])

  init(from decoder: Decoder) throws {
    let value = try decoder.singleValueContainer()
    if value.decodeNil() {
      self = .null
    } else if let bool = try? value.decode(Bool.self) {
      self = .bool(bool)
    } else if let number = try? value.decode(Double.self) {
      self = .number(number)
    } else if let string = try? value.decode(String.self) {
      self = .string(string)
    } else if let array = try? value.decode([ActivityJSON].self) {
      self = .array(array)
    } else {
      self = .object(try value.decode([String: ActivityJSON].self))
    }
  }

  func encode(to encoder: Encoder) throws {
    var value = encoder.singleValueContainer()
    switch self {
    case .null: try value.encodeNil()
    case .bool(let bool): try value.encode(bool)
    case .number(let number): try value.encode(number)
    case .string(let string): try value.encode(string)
    case .array(let array): try value.encode(array)
    case .object(let object): try value.encode(object)
    }
  }
}

/// What starts a Live Activity of any app, as `attributes` and `content-state` of the push
/// (LLP 1126.001 WP8). A server names this type in `attributes-type`.
struct ExactActivityAttributes: Codable, Hashable, Sendable {
  struct ContentState: Codable, Hashable, Sendable {
    var shape: String
    var state: ActivityJSON
  }

  var kind: String
  var generation: String
  var shape: String
}
