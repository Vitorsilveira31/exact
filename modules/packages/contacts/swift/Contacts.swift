import Contacts
import ContactsUI
import ExactAppModules
import ExactModules

@MainActor
private class OneContact: NSObject, @MainActor CNContactPickerDelegate,
  UIAdaptivePresentationControllerDelegate
{
  let finish: ([CNContact]) -> Void
  init(_ finish: @escaping ([CNContact]) -> Void) { self.finish = finish }

  func contactPicker(_ picker: CNContactPickerViewController, didSelect contact: CNContact) {
    finish([contact])
  }
  func contactPickerDidCancel(_ picker: CNContactPickerViewController) { finish([]) }
  func presentationControllerDidDismiss(_ controller: UIPresentationController) { finish([]) }
}

/// The picker offers several contacts when its delegate has this method.
private final class SeveralContacts: OneContact {
  func contactPicker(_ picker: CNContactPickerViewController, didSelect contacts: [CNContact]) {
    finish(contacts)
  }
}

extension ContactAddress {
  init(_ address: CNPostalAddress) {
    self.init(
      addressLine: address.street.split(whereSeparator: \.isNewline)
        .filter { !$0.allSatisfy(\.isWhitespace) }.map(String.init),
      dependentLocality: address.subLocality,
      city: address.city,
      region: address.state,
      postalCode: address.postalCode,
      country: address.isoCountryCode.isEmpty
        ? address.country : address.isoCountryCode.uppercased())
  }
}

extension ContactInfo {
  init(_ contact: CNContact, _ properties: [ContactProperty]) {
    let name =
      properties.contains(.name)
      ? CNContactFormatter.string(from: contact, style: .fullName) : nil
    self.init(
      name: name.map { [$0] } ?? [],
      email: properties.contains(.email) ? contact.emailAddresses.map { $0.value as String } : [],
      tel: properties.contains(.tel) ? contact.phoneNumbers.map(\.value.stringValue) : [],
      address: properties.contains(.address)
        ? contact.postalAddresses.map { ContactAddress($0.value) } : [])
  }
}

final class ExactContactsModule: ExactModule {
  func selectContacts(context call: CallContext, args: ExactContacts_SelectContactsArgs)
    async throws -> [ContactInfo]
  {
    let properties = args.properties
    guard !properties.isEmpty else {
      throw ModuleCallError.invalidArgument(
        field: "properties", detail: "Name at least one of name, email, tel and address.")
    }
    return try await context.present(call) { presenter, reply in
      let picker = CNContactPickerViewController()
      let finish = { (contacts: [CNContact]) in
        _ = reply.send(contacts.map { ContactInfo($0, properties) })
      }
      let delegate = args.multiple == true ? SeveralContacts(finish) : OneContact(finish)
      picker.delegate = delegate
      picker.presentationController?.delegate = delegate
      let addresses = [
        (ContactProperty.email, "emailAddresses.@count > 0"), (.tel, "phoneNumbers.@count > 0"),
        (.address, "postalAddresses.@count > 0"),
      ].filter { properties.contains($0.0) }.map(\.1)
      if !addresses.isEmpty {
        picker.predicateForEnablingContact = NSPredicate(
          format: addresses.joined(separator: " OR "))
      }
      // UIKit presents this picker after `present` returns, once its own process is ready. A call
      // that ends before that closes the picker when it arrives.
      var ended = false
      presenter.present(picker, animated: true) { [weak picker] in
        if ended { picker?.dismiss(animated: false) }
      }
      // Both delegates are weak. The presentation lease retains them until retirement.
      return { [weak picker, delegate] in
        ended = true
        withExtendedLifetime(delegate) { picker?.dismiss(animated: false) }
      }
    }
  }
}
