import Darwin
import Foundation

#if os(macOS)
  import Security

  private func allowsGroup(_ id: String, _ team: String?, _ groups: [String], _ validated: Bool)
    -> Bool
  {
    guard let team, !team.isEmpty, groups.contains(id) else { return false }
    return id.hasPrefix("group.") ? validated : id.hasPrefix(team + ".")
  }

  private func validatedEntitlements(_ code: SecCode) -> Bool {
    // SecCode.h documents a dynamic SecCode argument for this flag, but Swift imports
    // only the static signature. The returned dictionary follows the Copy rule.
    typealias DynamicInfo =
      @convention(c) (
        SecCode, SecCSFlags, UnsafeMutablePointer<Unmanaged<CFDictionary>?>
      ) -> OSStatus
    guard let security = CFBundleGetBundleWithIdentifier("com.apple.security" as CFString),
      let symbol = CFBundleGetFunctionPointerForName(
        security, "SecCodeCopySigningInformation" as CFString)
    else { return false }
    let copyInfo = unsafeBitCast(symbol, to: DynamicInfo.self)
    var result: Unmanaged<CFDictionary>?
    guard copyInfo(code, SecCSFlags(rawValue: kSecCSDynamicInformation), &result) == errSecSuccess,
      let fields = result?.takeRetainedValue() as? [String: Any],
      let status = fields[kSecCodeInfoStatus as String] as? UInt32
    else { return false }
    return status & 0x4000 != 0  // CS_ENTITLEMENTS_VALIDATED
  }

  private func authorized(_ id: String) -> Bool {
    var code: SecCode?
    var requirement: SecRequirement?
    var signingCode: SecStaticCode?
    var info: CFDictionary?
    guard SecCodeCopySelf([], &code) == errSecSuccess, let code,
      SecRequirementCreateWithString("anchor apple generic" as CFString, [], &requirement)
        == errSecSuccess,
      let requirement, SecCodeCheckValidity(code, [], requirement) == errSecSuccess,
      SecCodeCopyStaticCode(code, [], &signingCode) == errSecSuccess, let signingCode,
      SecCodeCopySigningInformation(
        signingCode, SecCSFlags(rawValue: kSecCSSigningInformation), &info)
        == errSecSuccess,
      let fields = info as? [String: Any],
      let entitlements = fields[kSecCodeInfoEntitlementsDict as String] as? [String: Any],
      let groups = entitlements["com.apple.security.application-groups"] as? [String]
    else { return false }
    let team = fields[kSecCodeInfoTeamIdentifier as String] as? String
    return allowsGroup(id, team, groups, id.hasPrefix("group.") && validatedEntitlements(code))
  }
#endif

final class GroupFiles: Sendable {
  private let directory: Int32

  static func shared() throws -> GroupFiles {
    #if os(macOS)
      guard authorized("GROUP_ID") else {
        throw CocoaError(
          .fileReadNoPermission,
          userInfo: [
            NSLocalizedDescriptionKey:
              "Sign the Mac app with its team's identity and authorize App Group GROUP_ID in the signature and any required provisioning profile."
          ])
      }
    #endif
    guard
      let root = FileManager.default.containerURL(
        forSecurityApplicationGroupIdentifier: "GROUP_ID")
    else { throw CocoaError(.fileReadNoPermission) }
    return try GroupFiles(root)
  }

  init(_ root: URL) throws {
    let path = root.appendingPathComponent("ExactFiles").path
    if mkdir(path, 0o700) != 0 && errno != EEXIST { throw Self.failure() }
    directory = open(path, O_RDONLY | O_DIRECTORY | O_NOFOLLOW)
    guard directory >= 0 else { throw Self.failure() }
  }

  deinit { close(directory) }

  private static func failure() -> POSIXError {
    POSIXError(POSIXErrorCode(rawValue: errno) ?? .EIO)
  }

  private func regular(_ info: stat) throws {
    // A concurrent rename can unlink this version during either stat call.
    guard info.st_mode & S_IFMT == S_IFREG, info.st_nlink <= 1 else {
      throw CocoaError(.fileReadNoPermission)
    }
  }

  private func exists(_ name: String) throws -> Bool {
    guard
      name.range(of: #"\A[A-Za-z0-9_-][A-Za-z0-9._-]{0,190}\z"#, options: .regularExpression) != nil
    else {
      throw CocoaError(.fileWriteInvalidFileName)
    }
    var info = stat()
    if fstatat(directory, name, &info, AT_SYMLINK_NOFOLLOW) != 0 {
      if errno == ENOENT { return false }
      throw Self.failure()
    }
    try regular(info)
    return true
  }

  func list() throws -> [String] {
    let fd = openat(directory, ".", O_RDONLY | O_DIRECTORY)
    guard fd >= 0 else { throw Self.failure() }
    guard let stream = fdopendir(fd) else {
      let error = Self.failure()
      close(fd)
      throw error
    }
    defer { closedir(stream) }
    var names = [String]()
    while true {
      errno = 0
      guard let entry = readdir(stream) else {
        if errno != 0 { throw Self.failure() }
        return names.sorted()
      }
      let name = withUnsafeBytes(of: entry.pointee.d_name) {
        String(decoding: $0.prefix { $0 != 0 }, as: UTF8.self)
      }
      if (try? exists(name)) == true { names.append(name) }
    }
  }

  func read(_ name: String) throws -> Data {
    guard try exists(name) else { throw CocoaError(.fileReadNoSuchFile) }
    let fd = openat(directory, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK)
    guard fd >= 0 else { throw Self.failure() }
    let file = FileHandle(fileDescriptor: fd, closeOnDealloc: true)
    var info = stat()
    guard fstat(fd, &info) == 0 else { throw Self.failure() }
    try regular(info)
    return try file.readToEnd() ?? Data()
  }

  func readText(_ name: String) throws -> String {
    guard let value = String(data: try read(name), encoding: .utf8) else {
      throw CocoaError(.fileReadInapplicableStringEncoding)
    }
    return value
  }

  func write(_ name: String, _ data: Data) throws {
    _ = try exists(name)
    let staged = "." + UUID().uuidString
    let fd = openat(directory, staged, O_WRONLY | O_CREAT | O_EXCL, 0o600)
    guard fd >= 0 else { throw Self.failure() }
    defer { unlinkat(directory, staged, 0) }
    let file = FileHandle(fileDescriptor: fd, closeOnDealloc: true)
    try file.write(contentsOf: data)
    try file.close()
    try Task.checkCancellation()
    guard renameat(directory, staged, directory, name) == 0 else { throw Self.failure() }
  }

  func remove(_ name: String) throws -> Bool {
    guard try exists(name) else { return false }
    if unlinkat(directory, name, 0) == 0 { return true }
    if errno == ENOENT { return false }
    throw Self.failure()
  }
}
