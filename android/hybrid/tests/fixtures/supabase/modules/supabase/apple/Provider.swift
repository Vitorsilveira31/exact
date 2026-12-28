import ExactAppModules
import Foundation

import struct ExactModules.CallContext

private let notesPath = "/rest/v1/notes"

private func checked(_ body: String) throws -> String {
  guard (1...2048).contains(body.utf16.count) else { throw Failure.invalid }
  return body
}

private func noteID(_ id: String) throws -> String {
  guard UUID(uuidString: id)?.uuidString.lowercased() == id else { throw Failure.invalid }
  return id
}

extension Project {
  func change(_ login: String, id: String, body: String?) async throws -> Bool {
    let path = try notesPath + "?select=id&id=eq." + noteID(id)
    return try await request(login) { login in
      let data = try await send(
        body == nil ? "DELETE" : "PATCH", path, login.access,
        body: try body.map { ["body": try checked($0)] }, prefer: "return=representation")
      return try JSONDecoder().decode([[String: String]].self, from: data).count == 1
    }
  }

  func function(_ login: String, _ name: String, photo: String? = nil) async throws -> String {
    try await request(login) { login in
      let args = try photo.map { ["path": login.userID + "/" + (try photoName($0))] } ?? [:]
      let data = try await send("POST", "/functions/v1/" + name, login.access, body: args)
      struct Answer: Decodable { let text: String }
      return try JSONDecoder().decode(Answer.self, from: data).text
    }
  }
}

final class SupabaseModule: ExactModule {
  var api = Project(project: "replace-with-project-ref", key: "replace-with-publishable-key")

  func openSession(context: CallContext, args: LocalSupabase_OpenSessionArgs) async throws -> String
  {
    try await api.open(args.createAfterSignOut)
  }

  func signOut(context: CallContext, args: LocalSupabase_SignOutArgs) async throws -> Bool {
    try await api.signOut(args.login)
  }

  func renewSession(context: CallContext, args: LocalSupabase_RenewSessionArgs) async throws -> Bool
  {
    try await api.request(args.login) { _ in true }
  }

  func linkApple(context: CallContext, args: LocalSupabase_LinkAppleArgs) async throws -> Bool {
    try await api.link(args.login, token: args.idToken, nonce: args.nonce)
  }

  func listNotes(context: CallContext, args: LocalSupabase_ListNotesArgs) async throws -> [Note] {
    try await api.request(args.login) { [api] login in
      let path = notesPath + "?select=id,body&order=created.desc,id.desc&limit=100"
      let data = try await api.send("GET", path, login.access)
      return try JSONDecoder().decode([Note].self, from: data)
    }
  }

  func pushNotes(context: CallContext, args: LocalSupabase_PushNotesArgs) async throws -> Bool {
    try await api.request(args.login) { [api] login in
      guard (1...100).contains(args.bodies.count) else { throw Failure.invalid }
      let rows = try args.bodies.map { ["body": try checked($0)] }
      try await api.send("POST", notesPath, login.access, body: rows)
      return true
    }
  }

  func saveNotes(context: CallContext, args: LocalSupabase_SaveNotesArgs) async throws -> Bool {
    try await api.request(args.login) { [api] login in
      guard (1...100).contains(args.notes.count) else { throw Failure.invalid }
      let rows = try args.notes.map { ["id": try noteID($0.id), "body": try checked($0.body)] }
      try await api.send(
        "POST", notesPath + "?on_conflict=id", login.access, body: rows,
        prefer: "resolution=merge-duplicates")
      return true
    }
  }

  func updateNote(context: CallContext, args: LocalSupabase_UpdateNoteArgs) async throws -> Bool {
    try await api.change(args.login, id: args.note.id, body: args.note.body)
  }

  func removeNote(context: CallContext, args: LocalSupabase_RemoveNoteArgs) async throws -> Bool {
    try await api.change(args.login, id: args.id, body: nil)
  }

  func summarizeNotes(context: CallContext, args: LocalSupabase_SummarizeNotesArgs) async throws
    -> String
  {
    try await api.function(args.login, "summarize-notes")
  }

  func describePhoto(context: CallContext, args: LocalSupabase_DescribePhotoArgs) async throws
    -> String
  {
    try await api.function(args.login, "describe-photo", photo: args.photo)
  }
}
