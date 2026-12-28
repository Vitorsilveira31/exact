import Foundation

// No pill of this app hears a press.
typealias PillPress = Void

@inline(__always) func pillPress(_: [Any], _: UInt32) -> PillPress {}

@inline(__always) func markPress(_: inout [NSAttributedString.Key: Any], _: PillPress) {}
