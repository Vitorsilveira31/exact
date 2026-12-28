import ExactAppModules
import ExactModules
import dnssd

// Stand in for the system's search, its questions and its clock. Each acts only when the check says so.
struct DispatchQueue: Sendable {
  static let main = DispatchQueue()
  nonisolated(unsafe) static var timers: [(at: DispatchTime, run: @MainActor () -> Void)] = []

  func asyncAfter(deadline: DispatchTime, execute run: @escaping @MainActor () -> Void) {
    Self.timers.append((deadline, run))
  }
}

struct DispatchTime: Comparable, Sendable {
  nonisolated(unsafe) static var clock = 0
  var seconds: Int

  static func now() -> DispatchTime { DispatchTime(seconds: clock) }
  static func + (time: DispatchTime, wait: DispatchTimeInterval) -> DispatchTime {
    guard case .seconds(let seconds) = wait else { preconditionFailure() }
    return DispatchTime(seconds: time.seconds + seconds)
  }
  static func < (a: DispatchTime, b: DispatchTime) -> Bool { a.seconds < b.seconds }
}

enum DispatchTimeInterval { case seconds(Int) }

struct NWInterface: Sendable {
  enum InterfaceType { case wifi, cellular, wiredEthernet }
  var type: InterfaceType
}

struct NWPath: Sendable { var availableInterfaces: [NWInterface] }

final class NWPathMonitor {
  nonisolated(unsafe) static var last: NWPathMonitor!
  var pathUpdateHandler: ((NWPath) -> Void)?
  var running = false

  init() { Self.last = self }
  func start(queue _: DispatchQueue) { running = true }
  func cancel() { running = false }
  func send(_ types: NWInterface.InterfaceType...) {
    pathUpdateHandler?(NWPath(availableInterfaces: types.map(NWInterface.init)))
  }
}

struct NWParameters {}
enum NWError { case dns(DNSServiceErrorType) }
enum NWEndpoint: Hashable {
  case service(name: String, type: String, domain: String, interface: String?)
  case url
}

final class NWBrowser {
  enum Descriptor { case bonjourWithTXTRecord(type: String, domain: String?) }
  enum State {
    case setup, ready
    case failed(NWError)
    case cancelled
    case waiting(NWError)
  }
  struct Record: Hashable { var dictionary: [String: String] }
  struct Result: Hashable {
    enum Metadata: Hashable {
      case none
      case bonjour(Record)
    }
    enum Change { case identical }
    var endpoint: NWEndpoint
    var metadata: Metadata
  }

  nonisolated(unsafe) static var started: [NWBrowser] = []
  var stateUpdateHandler: ((State) -> Void)?
  var browseResultsChangedHandler: ((Set<Result>, Set<Result.Change>) -> Void)?
  var running = false

  init(for service: Descriptor, using _: NWParameters) {
    guard case .bonjourWithTXTRecord("_speaker._tcp", "local.") = service else {
      preconditionFailure()
    }
  }
  func start(queue _: DispatchQueue) {
    running = true
    Self.started.append(self)
  }
  func cancel() { running = false }
  func finds(_ services: [String: [String: String]]) {
    browseResultsChangedHandler?(
      Set(
        services.map { name, txt in
          let service = NWEndpoint.service(
            name: name, type: "_speaker._tcp", domain: "local.", interface: nil)
          return Result(endpoint: service, metadata: .bonjour(Record(dictionary: txt)))
        }), [])
  }
}

/// The open questions, by the number that stands for the system's reference.
struct Question {
  var name: String
  var reply: DNSServiceResolveReply
  var context: UnsafeMutableRawPointer?
}
nonisolated(unsafe) var questions: [Int: Question] = [:]
nonisolated(unsafe) var asked = 0
nonisolated(unsafe) var refusals = 0

func DNSServiceResolve(
  _ ref: inout DNSServiceRef?, _: DNSServiceFlags, _: UInt32, _ name: String, _ type: String,
  _ domain: String,
  _ reply: @escaping DNSServiceResolveReply, _ context: UnsafeMutableRawPointer?
) -> DNSServiceErrorType {
  precondition(type == "_speaker._tcp" && domain == "local.")
  if refusals > 0 {
    refusals -= 1
    return DNSServiceErrorType(kDNSServiceErr_ServiceNotRunning)
  }
  asked += 1
  ref = DNSServiceRef(bitPattern: asked)
  questions[asked] = Question(name: name, reply: reply, context: context)
  return DNSServiceErrorType(kDNSServiceErr_NoError)
}

func DNSServiceSetDispatchQueue(_: DNSServiceRef?, _: DispatchQueue) -> DNSServiceErrorType {
  DNSServiceErrorType(kDNSServiceErr_NoError)
}

func DNSServiceRefDeallocate(_ ref: DNSServiceRef) {
  precondition(questions.removeValue(forKey: Int(bitPattern: ref)) != nil, "a question ended twice")
}

/// Answers the one open question about a service.
@MainActor func answer(_ name: String, _ host: String?, _ port: UInt16 = 0) {
  let open = questions.values.filter { $0.name == name }
  precondition(open.count == 1, "\(open.count) open questions about \(name)")
  let error = host == nil ? kDNSServiceErr_Unknown : kDNSServiceErr_NoError
  open[0].reply(
    nil, 0, 0, DNSServiceErrorType(error), nil, host, port.bigEndian, 0, nil, open[0].context)
}

@MainActor func pass(_ seconds: Int) {
  DispatchTime.clock += seconds
  let due = DispatchQueue.timers.filter { $0.at <= .now() }
  DispatchQueue.timers.removeAll { $0.at <= .now() }
  for timer in due { timer.run() }
}

@main struct Search {
  @MainActor static func main() async {
    let module = ExactLocalNetworkModule(context: ExactModuleContext())
    let input = ExactLocalNetwork_NearbyServicesStreamInput(type: "_speaker._tcp")
    let context = CallContext(
      sessionId: 1, generation: 1, owner: 1, requestId: 1, origin: .app, userActivation: false,
      foreground: true)
    let stream = module.nearbyServices(context: context, args: input)
    var values: [NearbyServices] = []
    var ended = false
    let reader = Task { @MainActor in
      for await value in stream { values.append(value) }
      ended = true
    }
    func until(_ what: String, _ met: () -> Bool) async {
      let deadline = ContinuousClock.now + .seconds(30)
      while !met() {
        precondition(ContinuousClock.now < deadline, "waited for \(what)")
        await Task.yield()
      }
    }
    /// The next value, as its status and then `name host port text`.
    func shows(_ expected: String...) async {
      await until("\(expected)") { !values.isEmpty }
      let value = values.removeFirst()
      let last =
        [value.status.rawValue]
        + value.services.map { service in
          ([service.name, service.host, String(service.port)]
            + service.txt.map { "\($0.key)=\($0.value)" })
            .joined(separator: " ")
        }
      precondition(last == expected, "expected \(expected), got \(last)")
    }

    // Nothing is said until the system reports the networks.
    let paths = NWPathMonitor.last!
    let browser = NWBrowser.started[0]
    browser.stateUpdateHandler?(.ready)
    paths.send(.cellular)
    await shows("unavailable")
    paths.send(.wifi, .cellular)
    await shows("searching")
    browser.stateUpdateHandler?(.waiting(.dns(DNSServiceErrorType(kDNSServiceErr_PolicyDenied))))
    await shows("denied")
    browser.stateUpdateHandler?(.ready)
    await shows("searching")

    // A service appears once its place is known, and a changed text asks for the place again.
    browser.finds(["Kitchen": ["room": "Hall", "id": "7"], "Attic": [:]])
    answer("Kitchen", "kitchen.example.", 8080)
    await shows("searching", "Kitchen kitchen.example 8080 id=7 room=Hall")
    answer("Attic", nil)
    precondition(questions.isEmpty)
    refusals = 1
    pass(1)
    pass(1)
    answer("Attic", "attic.example.", 80)
    await shows(
      "searching", "Attic attic.example 80", "Kitchen kitchen.example 8080 id=7 room=Hall")
    browser.finds(["Kitchen": ["room": "Hall", "id": "7"], "Attic": ["id": "8"]])
    await shows(
      "searching", "Attic attic.example 80 id=8", "Kitchen kitchen.example 8080 id=7 room=Hall")
    answer("Attic", "attic.example.", 81)
    await shows(
      "searching", "Attic attic.example 81 id=8", "Kitchen kitchen.example 8080 id=7 room=Hall")

    // The system ended the search. The list stays until the next one had its time, and each place is asked for again.
    browser.stateUpdateHandler?(
      .failed(.dns(DNSServiceErrorType(kDNSServiceErr_DefunctConnection))))
    precondition(!browser.running)
    pass(1)
    let next = NWBrowser.started[1]
    browser.finds([:])
    next.finds(["Attic": ["id": "8"]])
    answer("Attic", "attic.example.", 82)
    await shows(
      "searching", "Attic attic.example 82 id=8", "Kitchen kitchen.example 8080 id=7 room=Hall")
    pass(5)
    await shows("searching", "Attic attic.example 82 id=8")

    // The last reader leaves while a question is open.
    next.finds(["Attic": ["id": "9"]])
    await shows("searching", "Attic attic.example 82 id=9")
    precondition(questions.count == 1)
    module.destroy()
    await reader.value
    precondition(
      ended && values.isEmpty && !next.running && !paths.running && questions.isEmpty,
      "work left behind")
    next.stateUpdateHandler?(.failed(.dns(0)))
    pass(5)
    precondition(NWBrowser.started.count == 2 && questions.isEmpty, "work after the end")
  }
}
