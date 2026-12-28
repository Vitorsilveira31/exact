<!-- Published on exact.expo.dev. Keep contributor notes, LLPs, and checklists in README.md or issues/. -->

# Recipe: stop a live feed when its reader closes

Open a live feed only while someone is reading it, and release its connection when they leave.

On the **web**, **iOS** and **macOS**, gate a resource with `when`. Use
[declared server-sent events](../../../../web/DATA.md#follow-a-declared-stream)
or a [declared WebSocket stream](socket-ticket.md). Closing the gate
closes the connection and discards later events. Refresh to reconnect
after the stream ends, or set
[`reconnect`](socket-ticket.md#reconnect-after-a-drop) in `app.json`.

On the web, for a [trusted browser source](../../../../web/DATA.md#trusted-browser-sources)
that returns a `ReadableStream`, close the underlying connection in the
stream's `cancel()` method. Check that closing the gate releases the
connection and reopening it creates a new one. If the service uses
[single-use tickets](socket-ticket.md), request another ticket.

**Android, Linux and Windows** read both kinds of stream the same way. The
Exact 2 `fetch` option `exactStream` cannot open a socket in an Exact 3
named TypeScript source.
