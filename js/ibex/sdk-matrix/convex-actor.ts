// The app of `the_convex_client_reconnects` in js/ibex/tests/actor_sockets.rs.
import { ConvexClient } from "convex/browser"

let client: ConvexClient | undefined
let seen = "nothing"

export function watch(): string {
  if (!client) {
    client = new ConvexClient("https://a.example.test", { unsavedChangesWarning: false })
    client.onUpdate("widgets:list" as never, {} as never, (value: unknown) => { seen = String(value) })
  }
  return seen
}

export function __exactLocalPump() {
  return false
}
