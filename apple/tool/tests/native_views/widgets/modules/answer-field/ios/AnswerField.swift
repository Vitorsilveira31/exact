import ExactAppModules
import SwiftUI
import UIKit

@MainActor private final class Model: ObservableObject {
  @Published var text = ""
  @Published var shape = AnswerShape.automatic
  @Published var placeholder = ""

  var edits = Edits()
  weak var owner: AnswerField?
}

final class AnswerField: LocalAnswerField_AnswerField {
  private let model = Model()
  private lazy var content = UIHostingConfiguration {
    Editor(model: model)
  }.margins(.all, 0).makeContentView()
  override var view: UIView { content }

  override func update(_ props: Props) {
    model.owner = self
    if model.edits.accept(props.value, request: props.request), model.text != props.value {
      model.text = props.value
    }
    if model.shape != props.shape { model.shape = props.shape }
    if model.placeholder != props.placeholder { model.placeholder = props.placeholder }
  }

  override func destroy() {
    model.owner = nil
  }
}

private struct Editor: View {
  @ObservedObject var model: Model
  @FocusState private var focused: Bool

  var body: some View {
    let field = TextField(
      model.placeholder,
      text: Binding {
        model.text
      } set: { value in
        guard model.text != value else { return }
        model.edits.sent(value)
        model.text = value
        try? model.owner?.emitChanged(value)
      })
    Group {
      if #available(iOS 27, *) {
        field.textFieldStyle(.bordered).textInputBorderShape(border)
      } else {
        field.textFieldStyle(.roundedBorder)
      }
    }
    .focused($focused)
    .onChange(of: focused) { editing in
      if !editing, let value = model.edits.endEditing(), model.text != value {
        model.text = value
      }
    }
    .fixedSize(horizontal: false, vertical: true)
    .onGeometryChange(for: CGSize.self) {
      $0.size
    } action: {
      model.owner?.events.intrinsicSize($0)
    }
  }

  @available(iOS 27, *)
  private var border: TextInputBorderShape {
    switch model.shape {
    case .automatic: .automatic
    case .capsule: .capsule
    case .roundedRectangle: .roundedRectangle
    }
  }
}
