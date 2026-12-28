import CoreBluetooth
import ExactModules
import Foundation

func failure(_ code: String) -> ModuleCallError {
  let reason =
    switch code {
    case "InvalidServices": "Supply one or more Bluetooth service UUIDs."
    case "InvalidUUID": "Use a short or full Bluetooth UUID."
    case "InvalidValue": "Supply an even number of hexadecimal digits."
    case "PermissionDenied": "Allow Bluetooth access before scanning."
    case "OverflowError": "Readings were lost. Request the batch again."
    default: "Check the peripheral and reconnect."
    }
  return .custom(code: code, message: reason)
}

func uuid(_ text: String) throws -> UUID {
  var full = text
  if text.count == 4 || text.count == 8 {
    full = (text.count == 4 ? "0000" : "") + text + "-0000-1000-8000-00805f9b34fb"
  }
  guard let id = UUID(uuidString: full) else { throw failure("InvalidUUID") }
  return id
}

struct Attribute: Hashable {
  let service: UUID
  let characteristic: UUID

  init(_ service: String, _ characteristic: String) throws {
    self.service = try uuid(service)
    self.characteristic = try uuid(characteristic)
  }
}

func cb(_ id: UUID) -> CBUUID {
  let text = id.uuidString
  if text.hasSuffix("-0000-1000-8000-00805F9B34FB") {
    let short = text.prefix(8)
    return CBUUID(string: String(short.hasPrefix("0000") ? short.suffix(4) : short))
  }
  return CBUUID(nsuuid: id)
}

// A targeted discovery can replace the peripheral's list. Retain the objects
// that belong to this connection until its last reader or write leaves.
struct Discovery {
  private(set) var services = [UUID: CBService]()
  private(set) var characteristics = [Attribute: CBCharacteristic]()

  mutating func service(_ key: Attribute, _ values: [CBService]?, _ error: Error?) -> String? {
    guard error == nil else { return "GattError" }
    guard let service = values?.first(where: { $0.uuid == cb(key.service) }) else {
      return "NotFound"
    }
    services[key.service] = service
    return nil
  }

  mutating func characteristic(_ key: Attribute, _ values: [CBCharacteristic]?, _ error: Error?)
    -> String?
  {
    guard error == nil else { return "GattError" }
    guard let value = values?.first(where: { $0.uuid == cb(key.characteristic) }) else {
      return "NotFound"
    }
    characteristics[key] = value
    return nil
  }
}

func radioStatus(_ state: CBManagerState, _ authorization: CBManagerAuthorization, _ hidden: Bool)
  -> String?
{
  if state == .unsupported { return "unsupported" }
  guard state != .unknown, authorization != .notDetermined else { return nil }
  guard authorization == .allowedAlways else { return "unauthorized" }
  switch state {
  case .unauthorized: return "unauthorized"
  case .poweredOn: return hidden ? "off" : "on"
  default: return "off"
  }
}

// Each caller can retire independently while the system prompt stays open.
final class PermissionRequests: @unchecked Sendable {
  private let queue: DispatchQueue
  private var waiting = [UUID: AsyncStream<Bool>.Continuation]()

  init(_ queue: DispatchQueue) { self.queue = queue }

  func request(_ begin: @escaping @Sendable () -> Bool?) async -> Bool {
    guard !Task.isCancelled else { return false }
    let id = UUID()
    let (stream, reply) = AsyncStream<Bool>.makeStream()
    queue.async { [self] in
      if let answer = begin() {
        reply.yield(answer)
        reply.finish()
      } else {
        waiting[id] = reply
      }
    }
    defer { queue.async { [self] in waiting[id] = nil } }
    for await answer in stream { return answer }
    return false
  }

  func finish(_ allowed: Bool) {
    for reply in waiting.values {
      reply.yield(allowed)
      reply.finish()
    }
    waiting.removeAll()
  }
}

enum Command: Equatable {
  case notify(Attribute, Bool)
  case write(Attribute, Data)
}

enum RadioEvent {
  case state(String)
  case found(UUID, String, Int64, Set<UUID>)
}

enum LinkEvent {
  case done
  case failed(String)
  case packet(Attribute, Data)
}

struct Connection {
  let send: (Command) -> Void
  let close: () -> Void
}

protocol Radio {
  func start(_ report: @escaping (RadioEvent) -> Void)
  func scan(_ services: Set<UUID>)
  func connect(_ device: UUID, _ report: @escaping (LinkEvent) -> Void) -> Connection
  func stop()
}

typealias Feed<T> = AsyncThrowingStream<T, Error>

private final class Search {
  let services: Set<UUID>
  let output: Feed<ScanResult>.Continuation
  var devices = [Peripheral]()

  init(_ services: Set<UUID>, _ output: Feed<ScanResult>.Continuation) {
    self.services = services
    self.output = output
  }
}

private final class Pending {
  let id = UUID()
  let command: Command
  let reply: ((String?) -> Void)?

  init(_ command: Command, _ reply: ((String?) -> Void)? = nil) {
    self.command = command
    self.reply = reply
  }
}

private final class Link {
  let device: String
  var connection: Connection?
  var pending = [Pending]()
  var readers = [Attribute: [UUID: Feed<Packet>.Continuation]]()
  var sequences = [UUID: Int64]()
  init(_ device: String) { self.device = device }
}

private struct Known {
  let device: UUID
  let id = UUID().uuidString
  var chosen = false
}

// All mutable state, including radio callbacks and reader retirement, belongs to queue.
final class Central: @unchecked Sendable {
  let queue: DispatchQueue
  private let radio: Radio
  private var status: String?
  private var states = [UUID: Feed<BluetoothState>.Continuation]()
  private var searches = [UUID: Search]()
  private var filters = Set<UUID>()
  private var links = [String: Link]()
  private var known = [Known]()
  private var closed = false
  private let timeout: DispatchTimeInterval

  init(
    radio: Radio, queue: DispatchQueue = DispatchQueue(label: "exact.bluetooth"),
    timeout: DispatchTimeInterval = .seconds(10)
  ) {
    self.queue = queue
    self.radio = radio
    self.timeout = timeout
    queue.async { [self] in
      self.radio.start { [weak self] event in self?.receive(event) }
    }
  }

  private var reason: String { status == "unauthorized" ? "PermissionDenied" : "Disconnected" }

  private func receive(_ event: RadioEvent) {
    guard !closed else { return }
    switch event {
    case .state(let value):
      guard value != status else { return }
      status = value
      for state in states.values { state.yield(BluetoothState(status: value)) }
      if value != "on" {
        for search in searches.values { search.output.finish(throwing: failure(reason)) }
        searches.removeAll()
        update()
        for link in links.values { end(link, reason) }
      }
    case .found(let device, let name, let rssi, let services):
      var id = known.first { $0.device == device }?.id
      for search in searches.values where !search.services.isDisjoint(with: services) {
        let index = search.devices.firstIndex { $0.id == id }
        if index == nil && search.devices.count == 128 { continue }
        let peripheral = Peripheral(id: id ?? remember(device), name: name, rssi: rssi)
        id = peripheral.id
        if let index {
          guard search.devices[index] != peripheral else { continue }
          search.devices[index] = peripheral
        } else {
          search.devices.append(peripheral)
        }
        search.output.yield(ScanResult(devices: search.devices))
      }
    }
  }

  // Past 128 devices, forget the oldest that no scan lists and no reader or write has used.
  private func remember(_ device: UUID) -> String {
    let listed = searches.values.flatMap(\.devices).map(\.id)
    if known.count >= 128,
      let old = known.firstIndex(where: { !$0.chosen && !listed.contains($0.id) })
    {
      known.remove(at: old)
    }
    let entry = Known(device: device)
    known.append(entry)
    return entry.id
  }

  private func read<T: Sendable>(
    _ policy: Feed<T>.Continuation.BufferingPolicy = .bufferingNewest(1),
    open: @escaping @Sendable (Central, UUID, Feed<T>.Continuation) throws -> Void,
    stop: @escaping @Sendable (Central, UUID) -> Void
  ) -> Feed<T> {
    let id = UUID()
    let (stream, output) = Feed<T>.makeStream(bufferingPolicy: policy)
    queue.async { [self] in
      guard !closed else { return output.finish(throwing: CancellationError()) }
      do { try open(self, id, output) } catch { output.finish(throwing: error) }
    }
    output.onTermination = { [weak self] _ in
      guard let self else { return }
      self.queue.async { stop(self, id) }
    }
    return stream
  }

  func state() -> Feed<BluetoothState> {
    read { owner, id, output in
      owner.states[id] = output
      if let status = owner.status { output.yield(BluetoothState(status: status)) }
    } stop: {
      $0.states[$1] = nil
    }
  }

  func scan(_ services: [String]) -> Feed<ScanResult> {
    read { owner, id, output in
      guard let ids = try? Set(services.map(uuid)), !ids.isEmpty else {
        throw failure("InvalidServices")
      }
      guard owner.status == "on" else { throw failure(owner.reason) }
      owner.searches[id] = Search(ids, output)
      output.yield(ScanResult(devices: []))
      owner.update()
    } stop: { owner, id in
      owner.searches[id] = nil
      owner.update()
    }
  }

  private func update() {
    let next = Set(searches.values.flatMap(\.services))
    if filters == next { return }
    filters = next
    radio.scan(next)
  }

  func notifications(_ device: String, _ service: String, _ characteristic: String) -> Feed<Packet>
  {
    read(.bufferingOldest(32)) { owner, id, output in
      let key = try Attribute(service, characteristic)
      let link = try owner.link(device)
      link.readers[key, default: [:]][id] = output
      link.sequences[id] = 0
      if link.readers[key]?.count == 1 { owner.push(link, Pending(.notify(key, true))) }
    } stop: { owner, id in
      guard let link = owner.links[device], let key = try? Attribute(service, characteristic),
        link.readers[key]?.removeValue(forKey: id) != nil
      else { return }
      link.sequences[id] = nil
      if link.readers[key]?.isEmpty == true {
        link.readers[key] = nil
        // Don't wait for discovery if the only reader left before setup finished.
        if link.readers.isEmpty && !link.pending.isEmpty
          && link.pending.allSatisfy({ $0.reply == nil })
        {
          owner.end(link, "Cancelled")
        } else {
          owner.push(link, Pending(.notify(key, false)))
        }
      }
    }
  }

  func enqueue(
    _ device: String, _ service: String, _ characteristic: String, _ value: String,
    _ reply: @escaping (String?) -> Void
  ) {
    let digits = value.utf8
    guard (2...1024).contains(digits.count), digits.count.isMultiple(of: 2),
      value.allSatisfy({ $0.isASCII && $0.isHexDigit })
    else { return reply("InvalidValue") }
    var bytes = Data()
    var cursor = value.startIndex
    while cursor < value.endIndex {
      let next = value.index(cursor, offsetBy: 2)
      guard let byte = UInt8(value[cursor..<next], radix: 16) else { return reply("InvalidValue") }
      bytes.append(byte)
      cursor = next
    }
    guard let key = try? Attribute(service, characteristic) else { return reply("InvalidUUID") }
    guard let link = try? link(device) else { return reply(reason) }
    push(link, Pending(.write(key, bytes), reply))
  }

  private func link(_ device: String) throws -> Link {
    guard !closed, status == "on" else { throw failure(reason) }
    if let link = links[device] { return link }
    guard let index = known.firstIndex(where: { $0.id == device }) else {
      throw failure("Disconnected")
    }
    known[index].chosen = true
    let link = Link(device)
    links[device] = link
    link.connection = radio.connect(known[index].device) { [weak self, weak link] event in
      guard let self, let link, self.links[device] === link else { return }
      self.receive(link, event)
    }
    return link
  }

  private func push(_ link: Link, _ item: Pending) {
    link.pending.append(item)
    let device = link.device
    let identity = item.id
    queue.asyncAfter(deadline: .now() + timeout) { [weak self] in
      guard let self, let link = self.links[device],
        link.pending.contains(where: { $0.id == identity })
      else { return }
      self.end(link, "Timeout")
    }
    if link.pending.count == 1 { link.connection?.send(item.command) }
  }

  private func receive(_ link: Link, _ event: LinkEvent) {
    switch event {
    case .failed(let code): end(link, code)
    case .done:
      guard !link.pending.isEmpty else { return }
      link.pending.removeFirst().reply?(nil)
      if let next = link.pending.first {
        link.connection?.send(next.command)
      } else if link.readers.isEmpty {
        end(link, "Cancelled")
      }
    case .packet(let key, let bytes):
      guard let readers = link.readers[key] else { return }
      let value = bytes.map { String(format: "%02x", $0) }.joined()
      for (id, reader) in readers {
        let sequence = (link.sequences[id] ?? 0) + 1
        link.sequences[id] = sequence
        if case .dropped = reader.yield(Packet(sequence: sequence, value: value)) {
          reader.finish(throwing: failure("OverflowError"))
        }
      }
    }
  }

  private func end(_ link: Link, _ code: String) {
    links[link.device] = nil
    link.connection?.close()
    for item in link.pending { item.reply?(code) }
    for group in link.readers.values {
      for reader in group.values { reader.finish(throwing: failure(code)) }
    }
  }

  func close() {
    queue.async { [self] in
      closed = true
      for search in searches.values { search.output.finish() }
      for reader in states.values { reader.finish() }
      for link in links.values { end(link, "Cancelled") }
      searches.removeAll()
      states.removeAll()
      radio.stop()
    }
  }
}
