import ExactAppModules
import Foundation

import struct ExactModules.CallContext

final class GroupStorageModule: ExactModule {
  func listFiles(context: CallContext, args: LocalGroupStorage_ListFilesArgs) async throws
    -> [String]
  {
    try await files { try $0.list() }
  }

  func readFile(context: CallContext, args: LocalGroupStorage_ReadFileArgs) async throws -> [UInt8]
  {
    let name = args.name
    return try await files { try Array($0.read(name)) }
  }

  func writeFile(context: CallContext, args: LocalGroupStorage_WriteFileArgs) async throws -> Bool {
    let (name, data) = (args.name, args.data)
    return try await files {
      try $0.write(name, Data(data))
      return true
    }
  }

  func readText(context: CallContext, args: LocalGroupStorage_ReadTextArgs) async throws -> String {
    let name = args.name
    return try await files { try $0.readText(name) }
  }

  func writeText(context: CallContext, args: LocalGroupStorage_WriteTextArgs) async throws -> Bool {
    let (name, value) = (args.name, args.value)
    return try await files {
      try $0.write(name, Data(value.utf8))
      return true
    }
  }

  func removeFile(context: CallContext, args: LocalGroupStorage_RemoveFileArgs) async throws -> Bool
  {
    let name = args.name
    return try await files { try $0.remove(name) }
  }

  private func files<T: Sendable>(
    _ use: @escaping @Sendable (GroupFiles) throws -> T
  ) async throws -> T {
    let task = Task.detached {
      try Task.checkCancellation()
      return try use(GroupFiles.shared())
    }
    return try await withTaskCancellationHandler {
      try await task.value
    } onCancel: {
      task.cancel()
    }
  }
}
