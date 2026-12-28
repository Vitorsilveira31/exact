@MainActor func checkedModule() -> ExactModule.Type {
  let provider = MailHatches(context: ExactModuleContext())
  let first = UITextField()
  let second = UITextField()
  first.clearButtonMode = .always
  for field in [first, second, first] {
    provider.updateHatch("clear-reading", view: field, data: [:])
    precondition(field.clearButtonMode == .whileEditing)
  }
  provider.endHatch("clear-reading", view: first)
  precondition(first.clearButtonMode == .always && second.clearButtonMode == .whileEditing)
  provider.endHatch("clear-reading", view: second)
  precondition(second.clearButtonMode == .never)
  return MailHatches.self
}
