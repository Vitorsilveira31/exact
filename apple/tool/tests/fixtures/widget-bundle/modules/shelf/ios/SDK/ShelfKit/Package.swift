// swift-tools-version: 5.9
import PackageDescription

let package = Package(
  name: "ShelfKit",
  products: [.library(name: "ShelfKit", targets: ["ShelfKit"])],
  targets: [.target(name: "ShelfKit", resources: [.copy("empty.txt")])]
)
