@inline(__always) func plainSymbol(_ name: String) -> String { name }
@inline(__always) func symbolNamed<Image>(_ name: String, _ load: (String) -> Image?) -> Image? {
  load(name)
}
@inline(__always) func symbolName(_ name: String) -> String { name }
