@MainActor func restartWorkerWindow(_ host: SessionView, _ updates: [AppWindowUpdates.Update])
  -> Bool
{
  guard let start = updates.firstIndex(where: { $0.kind == 114 }) else { return false }
  let words = updates[start...].prefix(Int(updates[start].arg) + 1)
  return restartWindow(host, words.map { ($0.kind, $0.arg) })
}
