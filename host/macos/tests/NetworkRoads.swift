import Foundation

/// Every way in which `document` asks a server on this machine.
let roads = [
  "the document's call", "a child's call", "a refused child's call", "a call inside a child",
  "a call inside a srcdoc", "fetch", "beacon", "image", "preconnect",
]

/// One port for each road, for datagrams and connections.
@MainActor final class Server {
  private var sockets: [[Int32]] = []
  private(set) var ports: [UInt16] = []
  private var reached = Set<Int>()

  init() {
    while sockets.count < roads.count {
      let stream = socket(AF_INET, SOCK_STREAM, 0)
      let datagram = socket(AF_INET, SOCK_DGRAM, 0)
      var address = sockaddr_in()
      address.sin_family = sa_family_t(AF_INET)
      address.sin_addr.s_addr = inet_addr("127.0.0.1")
      var size = socklen_t(MemoryLayout<sockaddr_in>.size)
      let free = withUnsafeMutablePointer(to: &address) {
        $0.withMemoryRebound(to: sockaddr.self, capacity: 1) {
          precondition(bind(stream, $0, size) == 0 && getsockname(stream, $0, &size) == 0)
          return bind(datagram, $0, size) == 0
        }
      }
      // Another process can hold the same port for datagrams.
      guard free, listen(stream, 8) == 0 else {
        close(stream)
        close(datagram)
        continue
      }
      sockets.append([stream, datagram])
      ports.append(UInt16(bigEndian: address.sin_port))
    }
  }

  /// The roads on which something has arrived.
  func arrived() -> [String] {
    for (road, pair) in sockets.enumerated() {
      var polled = pair.map { pollfd(fd: $0, events: Int16(POLLIN), revents: 0) }
      if poll(&polled, 2, 0) > 0 { reached.insert(road) }
    }
    return reached.sorted().map { roads[$0] }
  }
}

func document(_ ports: [UInt16]) -> String {
  """
  <meta http-equiv="Content-Security-Policy" content="frame-src 'none'">
  <body><script>
    // WebKit stops loading a picture when a form is submitted, so this comes first.
    const form = document.createElement("form");
    form.innerHTML = "<button>";
    form.onsubmit = event => {
      event.preventDefault();
      document.title = "secure context: " + isSecureContext;
      parent.postMessage(document.title, "*");
    };
    document.body.append(form);
    form.firstChild.click();
    const ports = \(ports);
    function call(port, view) {
      const server = { urls: "stun:127.0.0.1:" + port };
      const peer = new view.RTCPeerConnection({ iceServers: [server] });
      (self.peers ??= []).push(peer);
      peer.createDataChannel("x");
      peer.setLocalDescription();
    }
    const child = attributes => {
      const frame = Object.assign(document.createElement("iframe"), attributes);
      document.body.append(frame);
      return frame.contentWindow;
    };
    const url = road => `http://127.0.0.1:${ports[road]}/`;
    [
      () => call(ports[0], window),
      () => call(ports[1], child({})),
      () => call(ports[2], child({ src: "data:,Refused" })),
      () => child({ src: `javascript:(${call})(${ports[3]}, self)` }),
      () => child({ srcdoc: `<script>(${call})(${ports[4]}, self)<\\/script>` }),
      () => fetch(url(5)).catch(() => 0),
      () => navigator.sendBeacon(url(6), "x"),
      () => { new Image().src = url(7); },
      () => {
        const hint = document.createElement("link");
        hint.rel = "preconnect";
        hint.href = url(8);
        document.head.append(hint);
      },
    ].forEach(road => { try { road() } catch {} });
  </script>
  """
}
