import AppKit

@MainActor func fillMacSlider(_ slider: NSSlider, _ row: ExactSceneFormControl?) {
  guard #available(macOS 26, *) else { return }
  let flags = row?.flags ?? 0
  let part = flags & 1 << 9 == 0 ? 0 : Double(flags >> 10) / Double(UInt32.max >> 10)
  let neutral = slider.minValue + part * (slider.maxValue - slider.minValue)
  if slider.neutralValue != neutral { slider.neutralValue = neutral }
}
