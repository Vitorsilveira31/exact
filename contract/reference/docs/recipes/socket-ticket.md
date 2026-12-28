<!-- Published on exact.expo.dev. Keep contributor notes, LLPs, and checklists in README.md or issues/. -->

# Recipe: subscribe to a WebSocket

Open a declared WebSocket, subscribe to a feed, and show the latest price it sends.

**Targets** Web, iOS, macOS, Android, Linux, Windows

Use a declared WebSocket when a feed waits for a subscription before it sends
the first price. For a feed that starts by itself, you can also use
[server-sent events](../../../../web/DATA.md#follow-a-declared-stream).
Install the programs that open a WebSocket for [Linux](../../../../docs/site/pages/platforms/linux.md#install-the-tools)
and [Windows](../../../../docs/site/pages/platforms/windows.md#install-the-tools).

In `app.contract`, point the subscription at the **source** `book`.
The resource `last` starts empty. Each text message must contain one
JSON value of type `Book`, for example `{"price":42}`.

```contract
type Book = { price: number }
source book() -> Book:
  url "wss://stream.example.com/ws"
source subscribe(method: string, params: string[]) -> bool:
  socket book
  body json

component App:
  resource last = book() as shape Book?
  mutation joined as shape bool queue
  state status = "Connecting"
  action opened:
    status = "Waiting for a price"
    send joined = subscribe("SUBSCRIBE", ["depth.200ms.SOL_USDC", "trade.SOL_USDC"])
  action record:
    status = "Live"
  action closed:
    status = failed(last) ? "Feed failed" : "Closed"
  action reconnect:
    refresh last
  view:
    column:
      text (failed(joined) ? "Subscription failed" : status)
      text (match last { case some(book) => book.price.toString(), case none => "No price" })
      button "Reconnect" press=reconnect
```

In `app.json`, grant the origin and name the resource that receives messages.

```json app.json
{
  "app": {"id": "dev.example.feed", "name": "Feed"},
  "grants": ["net.websocket wss://stream.example.com"],
  "event_streams": {
    "last": {"on_open": "opened", "on_event": "record", "on_end": "closed", "idle_ms": 60000}
  }
}
```

`send` writes one JSON object with the parameter names as keys. The mutation
returns `true` when the browser or the system accepts the message. An acknowledgement from
the service arrives separately on the stream. Use `queue` for several sends
in order. Each send belongs to the connection open during its action.
If there is no open connection, or it closes before the send leaves the
queue, the send fails with `InvalidStateError`. This includes a send in the
same action as `refresh last` or closing the resource gate. To send on the
new connection, use `on_open`.
More than 1 MiB waiting to leave fails the send with `QuotaExceededError`.

A binary message, invalid data, a message over 64 KiB or
[60 seconds without a sign of life](#notice-a-dead-connection) ends this stream
with a failure. `refresh last` opens a new connection. Each new connection runs
`opened` again. Closing the resource gate or leaving the page also closes
the connection.

## Notice a dead connection

`idle_ms` is the longest time without a sign of life from the server.

| Host | Signs of life |
|---|---|
| Web | The connection opens, or a message arrives |
| iOS, macOS, Android, Linux and Windows | The same, or the server answers a ping from the app |

Outside the web, the app sends a WebSocket ping when half of `idle_ms` has passed
without a sign of life. A quiet feed stays open while its server answers. A
server that stops answering ends the stream within `idle_ms`.

A web page cannot send a WebSocket ping. Set `idle_ms` above the longest
quiet time of the feed, or have the service send a message in between.
Pings from the server never renew the deadline. The browser, the system or, on
Android, Linux and Windows, Exact answers them without telling the app.

iOS and Android can suspend an app in the background, and its connections can end there. If more than
`idle_ms` has passed when the app returns, the stream ends once.
Connect again as described below.

## Reconnect after a drop

Add `"reconnect": true` to the stream in `app.json`.

```json app.json
{
  "app": {"id": "dev.example.feed", "name": "Feed"},
  "grants": ["net.websocket wss://stream.example.com"],
  "event_streams": {
    "last": {"on_open": "opened", "on_event": "record", "on_end": "closed", "idle_ms": 60000, "reconnect": true}
  }
}
```

When the connection fails, goes silent or is closed by the server, Exact opens
another one after 1, 2, 4, 8, 16 and then 30 seconds. A message, or a
connection that lasted 30 seconds, starts the delay at 1 second again.
`opened` runs on each connection, so the subscription is sent again.

`last` keeps its price and `pending(last)` is true until the next message. To
tell a first connection from a later one, match on `last`:

```text
text (!pending(last) ? "Live" : match last { case some(book) => "Reconnecting", case none => "Connecting" })
```

`closed` runs only if the stream ends for good, after a message that the app
cannot read or an update that it refuses. A send while no connection is open
still fails with `InvalidStateError`.

To choose the delays yourself, leave `reconnect` out. Set a state in `closed`,
and refresh the resource from a task that waits longer each time.

```contract
type Book = { price: number }
source book() -> Book:
  url "wss://stream.example.com/ws"

component App:
  state down = false
  state wait = 1000
  resource last = book() as shape Book?
  action record:
    wait = 1000
  action closed:
    down = true
  action again:
    down = false
    wait = min(30000, wait * 2)
    refresh last
  task retry when down:
    after(wait, again)
  view:
    text (down ? "Reconnecting" : match last { case some(book) => book.price.toString(), case none => "No price" })
```

```json app.json
{
  "app": {"id": "dev.example.feed", "name": "Feed"},
  "grants": ["net.websocket wss://stream.example.com"],
  "event_streams": {"last": {"on_event": "record", "on_end": "closed"}}
}
```

A price sets the delay back to one second. A button can run `again` to connect
at once.

## Follow one market at a time

The URL can take arguments. When `market` changes, Exact closes the first
connection and `last` returns to `none`. No later price of the first market
arrives. On iOS and macOS the system can close the connection before the
server receives the close frame with code 1000.

```contract
type Book = { price: number }
source book(market: string) -> Book:
  url "wss://stream.example.com/ws/{market}"

component App:
  state market = "SOL_USDC"
  state prices = 0
  resource last = book(market) as shape Book?
  action record:
    prices = prices + 1
  action choose(next: string):
    market = next
  view:
    column:
      text (match last { case some(book) => book.price.toString(), case none => "No price" })
      button "BTC" press=choose("BTC_USDC")
```

```json app.json
{
  "app": {"id": "dev.example.feed", "name": "Feed"},
  "grants": ["net.websocket wss://stream.example.com"],
  "event_streams": {"last": {"on_event": "record"}}
}
```

If the service has one URL for all markets, pass the market in an argument that
the URL does not use. Name an action in `on_open` that subscribes to it on each
new connection.

## Authenticate the connection

If the service selects a subprotocol, add
`header "Sec-WebSocket-Protocol" "graphql-transport-ws"` to `book`.
If you request a subprotocol, the connection fails unless the server selects it.

On iOS, macOS, Android, Linux and Windows, `book` can have other `header` lines
too, for example `header "X-Client" "{client}"` with the parameter `client`.
No host fills `{secret:name}` in a WebSocket header: iOS, macOS, Linux and
Windows do not open WebSocket streams with sign-in, and Android refuses secret
headers (`target-secret-header`). A browser cannot attach a header.
`exact check web` refuses these lines.

For a service you control, you can authenticate in the first JSON message.

On the web, if the service requires a single-use ticket in the upgrade URL, use a
[trusted browser source](../../../../web/DATA.md#trusted-browser-sources).
A refresh of a declared stream sends the same URL again, which would reuse the
ticket. Request a fresh ticket over authenticated HTTPS for each connection, consume it once
on the server and redact it from logs.

Release builds, Android and `exact check` for the web, Linux or Windows require
`wss:`. To test a loopback server over `ws:` on a host other than Android, add a
matching grant and make a development build:

- On the web, use `exact --static-web build . --dev --out dist`.
- On iOS and macOS, use `exact build ios --sdk simulator` or `exact build macos`.
- On Linux and Windows, use `exact dev linux` or `exact dev windows` and a
  numeric address such as `ws://127.0.0.1:8080`.

On the web, a page with these declarations cannot be a fragment or use
snapshots, and its app cannot use client navigation.
