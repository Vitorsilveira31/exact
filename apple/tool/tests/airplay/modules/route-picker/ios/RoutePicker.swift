import AVKit
import ExactAppModules
import UIKit

final class RoutePickerModule: ExactModule {
  override class var views: [String: ExactNativeFactory] {
    [Picker.tag: Picker.factory { _, events in Picker(events: events) }]
  }
}

private final class Picker: LocalRoutePicker_RoutePicker {
  private let picker = AVRoutePickerView()
  override var view: UIView { picker }

  override init(events: ExactNativeEvents) {
    super.init(events: events)
    picker.prioritizesVideoDevices = false
  }
}
