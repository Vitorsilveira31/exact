import AVFoundation
import CoreImage
import ExactAppModules
import ExactModules

#if os(macOS)
  import AppKit
#else
  import UIKit
#endif

/// Runs the scanner view over pictures from a file. The first failed check ends the run.
private func check(_ ok: Bool, _ message: String) {
  guard !ok else { return }
  print("FAIL \(message)")
  exit(1)
}

@main
struct Scanning {
  @MainActor static func main() async throws {
    var events: [(name: String, value: [String: Any])] = []
    let sink = ExactNativeEvents(
      emit: { _, text in
        let event = try! JSONSerialization.jsonObject(with: Data(text.utf8)) as! [String: Any]
        events.append(
          (event["exact:event"] as! String, (event["args"] as! [[String: Any]])[0]))
      }, onIntrinsicSize: { _ in })
    func values() -> [String] {
      defer { events = [] }
      return events.map { $0.value["rawValue"] as? String ?? $0.value["reason"] as! String }
        .sorted()
    }
    func until(_ message: String, _ ready: () -> Bool) async throws {
      for _ in 0..<400 where !ready() { try await Task.sleep(for: .milliseconds(50)) }
      check(ready(), message)
    }

    let module = ExactBarcodeScannerModule(context: ExactModuleContext())
    let factory = ExactBarcodeScannerModule.views.values.first!
    let scanner = try factory.create(module: module, props: [:], events: sink)
    let camera = FileCamera.last!
    // The left code is centred at (80, 120) and the right one at (240, 120).
    let picture = CIImage(
      contentsOf: URL(filePath: #filePath).deletingLastPathComponent()
        .appending(path: "tickets.png"))!
    let frame = CGRect(x: 0, y: 0, width: 320, height: 240)
    #if os(macOS)
      let lenses = MacCameras(devices: [
        ("webcam", .unspecified), ("external", .back), ("front", .front),
      ])
      check(lenses.id(.environment) == "external", "the scanner missed a non-default back camera")
      check(lenses.id(.user) == "front", "a webcam hid the front camera")
      let app = NSApplication.shared
      app.setActivationPolicy(.accessory)
      app.finishLaunching()
      let panel = NSWindow(
        contentRect: frame, styleMask: [.titled, .miniaturizable], backing: .buffered, defer: false)
      panel.isReleasedWhenClosed = false
      let window = panel.contentView!
      panel.orderFront(nil)
    #else
      let window = UIWindow(frame: frame)
    #endif
    scanner.view.frame = CGRect(x: 0, y: 0, width: 160, height: 240)

    try scanner.setProps([:])
    // The camera would start in a task that the main actor runs before this one.
    await Task {}.value
    check(!camera.running, "the camera ran outside a window")
    window.addSubview(scanner.view)
    try await until("the camera did not start in a window") { camera.running }

    check(camera.id == "environment", "the first camera is not the back camera")

    camera.show(picture)
    check(events.count == 1, "a code outside the view was reported")
    let code = events[0].value
    let box = code["boundingBox"] as! [String: Double]
    let clockwise = [[true, true], [false, true], [false, false], [true, false]]
    func corners(_ code: [String: Any]) -> [[Bool]] {
      (code["cornerPoints"] as! [[String: Double]]).map { [$0["x"]! < 80, $0["y"]! < 120] }
    }
    check(
      events[0].name == "detect" && code["format"] as? String == "qr_code"
        && abs(box["x"]! + box["width"]! / 2 - 80) < 3
        && abs(box["y"]! + box["height"]! / 2 - 120) < 3,
      "the code has the wrong name or place: \(code)")
    check(
      corners(code) == clockwise,
      "the corners do not run clockwise from the top left")
    check(values() == ["ticket 42"], "the code has the wrong value")

    #if os(macOS)
      let view = scanner.view
      let preview = view.layer as! AVCaptureVideoPreviewLayer
      let original = preview.isGeometryFlipped
      let rect = CGRect(x: 20, y: 42, width: 60, height: 35)
      let outline = [
        CGPoint(x: 20, y: 42), CGPoint(x: 20, y: 77),
        CGPoint(x: 80, y: 77), CGPoint(x: 80, y: 42),
      ]
      for flipped in [false, true] {
        preview.isGeometryFlipped = flipped
        check(preview.bounds.size == CGSize(width: 160, height: 240), "wrong preview size")
        let sighting = Sighting(
          format: .qrCode, value: "layer-\(flipped)", box: view.convertToLayer(rect),
          corners: outline.map { view.convertToLayer($0) })
        camera.report?(camera.id, .found([sighting]))
        check(events.count == 1, "the preview lost a code")
        let detected = events.removeFirst().value
        check(
          detected["boundingBox"] as? [String: Double]
            == ["x": 20, "y": 42, "width": 60, "height": 35],
          "wrong preview bounds")
        check(
          detected["cornerPoints"] as? [[String: Double]]
            == [0, 3, 2, 1].map { ["x": outline[$0].x, "y": outline[$0].y] },
          "wrong preview corners")
      }
      preview.isGeometryFlipped = original
    #endif

    scanner.view.frame.size.width = 320
    camera.show(picture)
    check(values() == ["ticket 43"], "a second code did not report itself alone")
    for _ in 0..<2 {
      try await Task.sleep(for: .milliseconds(600))
      camera.show(picture)
    }
    check(values() == [], "a code that stayed in the picture was reported again")
    try await Task.sleep(for: .milliseconds(1100))
    camera.show(picture)
    check(
      values() == ["ticket 42", "ticket 43"], "a code that came back was not reported")

    // The right code of the picture is on the left of its mirror.
    camera.calls = []
    FileCamera.asking = true
    try scanner.setProps(["facing": "user", "formats": #"["qr_code"]"#])
    check(camera.calls == [], "the switch asked something of the camera that goes")
    try await Task.sleep(for: .milliseconds(1100))
    camera.show(picture)
    check(values() == [], "the camera that goes reported a code")
    FileCamera.asking = false
    try await until("the camera did not switch") { camera.id == "user" }
    check(camera.calls == ["start user"], "the switch stopped the camera")
    camera.report?("environment", .started)
    camera.report?("environment", .failed("Late"))
    camera.report?("user", .started)
    #if os(macOS)
      let expected = ["start user", "mirror true", "follow user"]
    #else
      let expected = ["start user", "follow user"]
    #endif
    check(
      camera.calls == expected && events.isEmpty,
      "a late report of the earlier camera counted")
    scanner.view.frame.size.width = 160
    camera.show(picture, mirrored: true)
    check(
      events.count == 1 && corners(events[0].value) == clockwise,
      "the corners of a mirrored code do not run clockwise from the top left")
    let reflected = events[0].value["boundingBox"] as! [String: Double]
    check(abs(reflected["x"]! + reflected["width"]! / 2 - 80) < 3, "wrong mirrored bounds")
    check(values() == ["ticket 43"], "the mirrored picture reported the wrong code")
    scanner.view.frame.size.width = 320
    try scanner.setProps([:])
    try await until("the camera did not switch back") { camera.id == "environment" }
    camera.show(picture)
    check(values() == ["ticket 42", "ticket 43"], "a new camera did not report its codes")

    try scanner.setProps(["active": "false"])
    check(!camera.running, "the camera ran while the view was not active")
    camera.tracksDirections = true
    camera.calls = []
    try scanner.setProps([:])
    try await until("the scanner did not request directions") {
      camera.directions != nil || camera.running
    }
    check(!camera.running, "the scanner started before the first direction map")
    let change = camera.directions!
    change(["back"], ["front"])
    change(["other", "back"], ["front"])
    check(camera.calls == ["start back"], "a matching camera restarted")
    change(["front"], ["back"])
    change(["front"], ["back"])
    check(camera.calls == ["start back", "start front"], "the scanner did not switch once")
    camera.report?("front", .started)
    check(camera.calls.suffix(2) == ["mirror false", "follow front"], "the book was mirrored")
    let late = Sighting(format: .qrCode, value: "late", box: .zero, corners: [])
    camera.report?("back", .found([late]))
    camera.show(picture)
    check(values() == ["ticket 42", "ticket 43"], "the wrong input reported codes")
    try scanner.setProps(["active": "false"])
    change(["back"], ["front"])
    check(!camera.running, "a late direction map restarted the camera")
    camera.directions = nil
    try scanner.setProps(["facing": "user"])
    try await until("the user camera did not request directions") { camera.directions != nil }
    camera.directions?(["front"], ["back"])
    camera.report?("back", .started)
    check(camera.calls.suffix(2) == ["mirror true", "follow back"], "the reader was not mirrored")
    camera.directions?(["back"], [])
    check(camera.calls.last == "mirror false", "the fallback camera stayed mirrored")
    camera.tracksDirections = false

    for only in FacingMode.allCases {
      FileCamera.cameras = [only]
      for wanted in FacingMode.allCases {
        camera.calls = []
        try scanner.setProps(["active": "false"])
        try scanner.setProps(["facing": wanted.rawValue])
        try await until("a device with one camera did not use it") {
          camera.calls.last == "start \(only.rawValue)"
        }
      }
    }
    FileCamera.cameras = FacingMode.allCases

    let known = Array(ScannerFormats.names.keys)
    let context = CallContext(
      sessionId: 1, generation: 1, owner: 1, requestId: 1, origin: .app, userActivation: false,
      foreground: true)
    let supported = try await module.getSupportedFormats(
      context: context, args: ExactBarcodeScanner_GetSupportedFormatsArgs())
    check(supported == BarcodeFormat.allCases, "the list of formats is wrong: \(supported)")
    for format in supported {
      check(
        !ScannerFormats.types(of: [format], among: known).isEmpty, "\(format) finds no code")
    }
    check(
      ScannerFormats.types(of: [.qrCode, .aztec], among: [.qr, .ean13]) == [.qr]
        && ScannerFormats.types(of: [.aztec], among: [.qr]).isEmpty,
      "a format that the camera cannot read was searched")

    try scanner.setProps(["torch": "true", "active": "false"])
    check(!camera.running, "the camera ran while the view was not active")
    camera.show(picture)
    camera.calls = []
    camera.report?(camera.id, .started)
    check(
      values() == [] && camera.calls == [], "a report counted while the view was not active")
    try scanner.setProps(["torch": "true", "formats": #"["upc_a"]"#])
    try await until("the camera did not start again") { camera.running }
    check(camera.torch, "the torch did not reach the camera")
    let milk = [Sighting(format: .ean13, value: "0012345678905", box: .zero, corners: [])]
    let bent = Sighting(
      format: .ean13, value: "4006381333931", box: .zero,
      corners: [CGPoint(x: 3, y: 1), CGPoint(x: 1, y: 2), CGPoint(x: 2, y: 5)])
    camera.show(picture)
    camera.report?(camera.id, .found(milk))
    check(values() == ["012345678905"], "UPC-A did not arrive alone with its 12 digits")
    try scanner.setProps(["formats": #"["ean_13"]"#])
    camera.report?(camera.id, .found(milk))
    check(values() == ["0012345678905"], "EAN-13 lost a digit")
    check(!camera.torch, "the torch stayed lit")
    camera.report?(camera.id, .found([bent]))
    let points = events[0].value["cornerPoints"] as! [[String: Double]]
    check(points.map { $0["x"] } == [3, 1, 2], "an outline without four corners was turned")
    events = []

    camera.report?(camera.id, .failed("Stopped"))
    check(!camera.running, "the camera ran on after it failed")
    check(events.last?.value["message"] as? String == "Stopped", "a failure was silent")
    check(values() == ["failed"], "a failure had the wrong reason")
    camera.calls = []
    try scanner.setProps(["formats": #"["ean_13"]"#])
    await Task {}.value
    check(camera.calls == [], "a failed camera started without a change")
    try scanner.setProps([:])
    try await until("other formats did not start a camera that failed") { camera.running }

    scanner.view.removeFromSuperview()
    check(!camera.running, "the camera ran after the view left its window")
    FileCamera.allows = false
    window.addSubview(scanner.view)
    try await until("a refused permission was silent") { !events.isEmpty }
    check(!camera.running && values() == ["denied"], "a refused permission ran the camera")
    scanner.view.removeFromSuperview()
    FileCamera.cameras = []
    #if os(iOS)
      FileCamera.allows = true
    #endif
    window.addSubview(scanner.view)
    try await until("a missing camera was silent") { !events.isEmpty }
    check(values() == ["missing"], "a missing camera had the wrong reason")

    FileCamera.allows = true
    FileCamera.cameras = FacingMode.allCases
    scanner.view.removeFromSuperview()
    window.addSubview(scanner.view)
    try await until("the camera did not start before destroy") { camera.running }
    #if os(macOS)
      scanner.view.isHidden = true
      check(!camera.running, "a hidden view kept scanning")
      scanner.view.isHidden = false
      try await until("showing the view did not resume scanning") { camera.running }
      panel.orderOut(nil)
      check(!camera.running, "a hidden window kept scanning")
      panel.orderFront(nil)
      try await until("showing the window did not resume scanning") { camera.running }
      panel.miniaturize(nil)
      try await until("the window did not minimize") { panel.isMiniaturized }
      check(!camera.running, "a minimized window kept scanning")
      panel.deminiaturize(nil)
      try await until("restoring the window did not resume scanning") { camera.running }
      app.hide(nil)
      try await until("the app did not hide") { app.isHidden }
      check(!camera.running, "a hidden app kept scanning")
      app.unhideWithoutActivation()
      try await until("showing the app did not resume scanning") { camera.running }
      panel.close()
      camera.show(picture)
      check(!camera.running && events.isEmpty, "a closed window delivered a code")
    #endif
    scanner.destroy()
    check(!camera.running, "destroy left the camera running")
    print("passed")
  }
}
