import Foundation
import UniformTypeIdentifiers

extension LinkPhoto {
  static func collection(
    _ paths: [String], _ names: [String], _ resources: URL?, _ storage: ExactAppFiles
  ) -> [LinkPhoto]? {
    guard paths.filter({ $0.hasPrefix("app:/") }).count <= 20 else {
      NSLog("A drag carries at most 20 app files.")
      return nil
    }
    let grants = resources?.appendingPathComponent("ExactDragReads.json")
    let data = grants.flatMap { try? Data(contentsOf: $0) }
    let reads = data.flatMap { try? JSONDecoder().decode([String].self, from: $0) } ?? []
    var remaining = 512 << 20
    var files = [LinkPhoto]()
    var directories = [URL]()
    for (path, name) in zip(paths, names) {
      let file: LinkPhoto?
      if path.hasPrefix("app:/") {
        file = saved(path, name, storage, reads, remaining)
        if let file { directories.append(file.url.deletingLastPathComponent()) }
      } else {
        file = resources.flatMap { LinkPhoto(path, named: name, resources: $0) }
      }
      guard let file, file.size <= remaining else {
        NSLog("Cannot drag %@. Check the file, name, fs.read grant and size.", path)
        for dir in directories { try? FileManager.default.removeItem(at: dir) }
        return nil
      }
      remaining -= file.size
      files.append(file)
    }
    // A receiving app can open the file after the dragging session ends.
    if !directories.isEmpty {
      DispatchQueue.global(qos: .utility).asyncAfter(deadline: .now() + 3600) { [directories] in
        for dir in directories { try? FileManager.default.removeItem(at: dir) }
      }
    }
    return files
  }

  private static func saved(
    _ path: String, _ name: String, _ storage: ExactAppFiles, _ reads: [String], _ remaining: Int
  ) -> LinkPhoto? {
    let bytes = path.utf8
    guard visible(name), name.utf8.count <= 255,
      bytes.starts(with: "app:/tmp/".utf8)
        || (bytes.starts(with: "app:/data/".utf8)
          && reads.contains {
            bytes.elementsEqual($0.utf8) || bytes.starts(with: ($0 + "/").utf8)
          }),
      let opened = try? storage.open(path),
      opened.info.st_size <= remaining
    else { return nil }

    // Clone the open descriptor. A download can replace the path during the drag.
    let manager = FileManager.default
    let temporary =
      storage.mac.map { URL(fileURLWithPath: $0.temporary) } ?? manager.temporaryDirectory
    let directory = temporary.appendingPathComponent(UUID().uuidString)
    let copy = directory.appendingPathComponent(name)
    do {
      try manager.createDirectory(
        at: directory, withIntermediateDirectories: false,
        attributes: [.posixPermissions: 0o700])
    } catch { return nil }
    guard fclonefileat(opened.file.fileDescriptor, AT_FDCWD, copy.path, 0) == 0 else {
      try? manager.removeItem(at: directory)
      return nil
    }
    return LinkPhoto(
      url: copy, path: path, size: Int(opened.info.st_size), name: name,
      type: UTType(filenameExtension: copy.pathExtension) ?? .data)
  }
}
