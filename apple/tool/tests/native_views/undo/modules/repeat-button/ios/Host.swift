import SwiftUI
import UIKit

@MainActor func makeHost(_ state: ActionState) -> UIView {
  UIHostingConfiguration { UndoControl(state: state) }.margins(.all, 0).makeContentView()
}
