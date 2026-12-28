struct LeftwardScrolls {
  @inline(__always) init(
    _ host: SessionView, _ snapshot: Snapshot, _ revision: Revision, _ replaced: [UInt32]
  ) {}
  @inline(__always) func restart(_ renewed: [UInt32]) {}
  @inline(__always) func restore(
    _ host: SessionView, _ snapshot: Snapshot, moved: (UInt32, UIScrollView) -> Void
  ) {}
}
@inline(__always) func scrollsLeft(_ host: SessionView, _ id: UInt32) -> Bool { false }
