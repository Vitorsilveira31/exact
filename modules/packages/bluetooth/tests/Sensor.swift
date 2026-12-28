import CoreBluetooth
import ExactModules
import Foundation

private final class Sensor: Radio {
  var report: ((RadioEvent) -> Void)?
  var callbacks = [(LinkEvent) -> Void]()
  var scans = [Set<UUID>]()
  var commands = [Command]()
  var devices = [UUID]()
  var closed = 0

  func start(_ report: @escaping (RadioEvent) -> Void) {
    self.report = report
    report(.state("on"))
  }

  func scan(_ services: Set<UUID>) { scans.append(services) }

  func connect(_ device: UUID, _ reply: @escaping (LinkEvent) -> Void) -> Connection {
    devices.append(device)
    callbacks.append(reply)
    return Connection(send: { self.commands.append($0) }, close: { self.closed += 1 })
  }
  func stop() {}
}

@main struct SensorTest {
  static func main() async throws {
    precondition(radioStatus(.unknown, .allowedAlways, false) == nil)
    precondition(radioStatus(.poweredOn, .allowedAlways, false) == "on")
    precondition(radioStatus(.poweredOn, .allowedAlways, true) == "off")
    precondition(radioStatus(.unsupported, .notDetermined, false) == "unsupported")
    await cancelRequest()
    try discover()
    let sensor = Sensor()
    let central = Central(radio: sensor)
    let strap = UUID()
    var id = ""
    let key = try Attribute("180D", "2A37")
    let long = try Attribute("0000180d-0000-1000-8000-00805f9b34fb", "2a37")
    precondition(key == long)
    let queue = central.queue
    func expectFailure<T>(_ code: String, _ stream: AsyncThrowingStream<T, Error>) async throws
      -> [T]
    {
      var values = [T]()
      do {
        for try await value in stream { values.append(value) }
        fatalError("Missing failure")
      } catch ModuleCallError.custom(let actual, _) {
        precondition(actual == code, actual)
      }
      return values
    }
    var states = central.state().makeAsyncIterator()
    let initial = try await states.next()
    precondition(initial?.status == "on")
    _ = try await expectFailure("InvalidServices", central.scan([]))
    let scan = central.scan(["180D"])
    queue.sync {
      precondition(sensor.scans.last == [key.service])
      sensor.report?(.found(strap, "Band", -51, [key.service]))
    }
    for try await result in scan where !result.devices.isEmpty {
      id = result.devices[0].id
      break
    }
    await retire(scan)
    queue.sync { precondition(sensor.scans.last == []) }
    let first = central.notifications(id, "180d", "2a37")
    let second = central.notifications(id, "180D", "2A37")
    queue.sync {
      precondition(sensor.callbacks.count == 1 && sensor.devices == [strap])
      precondition(sensor.commands == [.notify(key, true)])
      let event = sensor.callbacks[0]
      event(.done)
      for value in [72, 72, 73] { event(.packet(key, Data([0, UInt8(value)]))) }
      event(.failed("Disconnected"))
    }
    for reader in [first, second] {
      let packets = try await expectFailure("Disconnected", reader)
      precondition(packets.map(\.sequence) == [1, 2, 3])
      precondition(packets.map(\.value) == ["0048", "0048", "0049"])
    }
    let burst = central.notifications(id, "180D", "2A37")
    queue.sync {
      precondition(sensor.closed == 1 && sensor.callbacks.count == 2)
      sensor.callbacks[0](.failed("Disconnected"))
      sensor.callbacks[1](.done)
      for _ in 0...32 { sensor.callbacks[1](.packet(key, Data([1]))) }
    }
    let accepted = try await expectFailure("OverflowError", burst)
    precondition(accepted.count == 32)
    let live = central.notifications(id, "180D", "2A37")
    queue.sync { sensor.report?(.state("unauthorized")) }
    _ = try await expectFailure("PermissionDenied", live)
    let denied = try await states.next()
    precondition(denied?.status == "unauthorized")
    queue.sync { sensor.report?(.state("on")) }
    let concurrent = central.notifications(id, "180D", "2A37")
    let history = Replies()
    let control = try Attribute("FF00", "FF01")
    queue.sync {
      let count = sensor.callbacks.count
      let event = sensor.callbacks.last!
      event(.done)
      central.enqueue(id, "FF00", "FF01", "01", history.append)
      precondition(
        sensor.callbacks.count == count && sensor.commands.last == .write(control, Data([1])))
      event(.packet(key, Data([0, 72])))
      precondition(history.codes.isEmpty)
      event(.done)
      precondition(history.codes == ["ok"])
    }
    var packets = concurrent.makeAsyncIterator()
    let packet = try await packets.next()
    precondition(packet?.value == "0048")
    await retire(concurrent)
    queue.sync {
      precondition(sensor.commands.last == .notify(key, false))
      sensor.callbacks.last?(.done)
    }

    let replies = Replies()
    queue.sync {
      for byte in ["01", "02"] {
        central.enqueue(id, "180D", "2A39", byte, replies.append)
      }
      precondition(
        replies.codes.isEmpty
          && sensor.commands.last == .write(try! Attribute("180D", "2A39"), Data([1])))
      sensor.callbacks.last?(.done)
      precondition(
        replies.codes == ["ok"]
          && sensor.commands.last == .write(try! Attribute("180D", "2A39"), Data([2])))
      sensor.callbacks.last?(.failed("Disconnected"))
      precondition(replies.codes == ["ok", "Disconnected"])
    }
    let shared = central.notifications(id, "180D", "2A37")
    let other = central.notifications(id, "180D", "2A37")
    let before = queue.sync {
      sensor.callbacks.last?(.done)
      return sensor.closed
    }
    await retire(shared)
    queue.sync { precondition(sensor.closed == before) }
    await retire(other)
    queue.sync {
      precondition(sensor.commands.last == .notify(key, false))
      sensor.callbacks.last?(.done)
      precondition(sensor.closed == before + 1)
    }

    // A crowd past the 128 listed devices leaves the listed and the used IDs valid.
    let crowd = (0..<300).map { _ in UUID() }
    let busy = central.scan(["180D"])
    queue.sync {
      for device in crowd { sensor.report?(.found(device, "", -70, [key.service])) }
    }
    var listed = [Peripheral]()
    for try await result in busy where !result.devices.isEmpty {
      listed = result.devices
      break
    }
    precondition(listed.count == 128)
    for (name, device) in [(listed[0].id, crowd[0]), (listed[127].id, crowd[127]), (id, strap)] {
      let reader = central.notifications(name, "180D", "2A37")
      queue.sync {
        precondition(sensor.devices.last == device)
        sensor.callbacks.last?(.failed("Disconnected"))
      }
      _ = try await expectFailure("Disconnected", reader)
    }
    central.close()

    let quiet = Sensor()
    let slow = Central(radio: quiet, timeout: .nanoseconds(0))
    let one = slow.scan(["180D"])
    slow.queue.sync { quiet.report?(.found(strap, "Band", -51, [key.service])) }
    for try await result in one where !result.devices.isEmpty {
      id = result.devices[0].id
      break
    }
    let target = id
    let code = await withCheckedContinuation { reply in
      slow.queue.async {
        slow.enqueue(target, "180D", "2A39", "03") { reply.resume(returning: $0) }
      }
    }
    precondition(code == "Timeout")
    slow.close()
  }

  static func cancelRequest() async {
    let queue = DispatchQueue(label: "strap")
    let requests = PermissionRequests(queue)
    let (started, ready) = AsyncStream<Void>.makeStream()
    let request = Task {
      await requests.request {
        ready.yield()
        return nil
      }
    }
    var prompts = started.makeAsyncIterator()
    await prompts.next()
    request.cancel()
    let granted = await request.value
    precondition(!granted)
    let next = Task {
      await requests.request {
        ready.yield()
        return nil
      }
    }
    await prompts.next()
    queue.sync { requests.finish(true) }
    let allowed = await next.value
    precondition(allowed)
  }

  static func discover() throws {
    var discovery = Discovery()
    let measurement = try Attribute("180D", "2A37")
    let control = try Attribute("FF00", "FF01")
    let reset = try Attribute("180D", "2A39")
    let strap = CBMutableService(type: cb(measurement.service), primary: true)
    let vendor = CBMutableService(type: cb(control.service), primary: true)
    let sample = CBMutableCharacteristic(
      type: cb(measurement.characteristic), properties: .notify, value: nil, permissions: [])
    let write = CBMutableCharacteristic(
      type: cb(control.characteristic), properties: .write, value: nil, permissions: [])
    let other = CBMutableCharacteristic(
      type: cb(reset.characteristic), properties: .write, value: nil, permissions: [])
    precondition(discovery.service(measurement, [strap], nil) == nil)
    precondition(discovery.characteristic(measurement, [sample], nil) == nil)
    precondition(discovery.service(control, [vendor], nil) == nil)
    precondition(discovery.characteristic(control, [write], nil) == nil)
    precondition(discovery.characteristic(reset, [other], nil) == nil)
    precondition(discovery.services[measurement.service] === strap)
    precondition(discovery.characteristics[measurement] === sample)
    precondition(discovery.characteristics[control] === write)
    let error = CBError(.connectionTimeout)
    precondition(discovery.service(control, nil, error) == "GattError")
    precondition(discovery.characteristic(control, nil, error) == "GattError")
    precondition(discovery.service(control, [strap], nil) == "NotFound")
    precondition(discovery.characteristic(measurement, [other], nil) == "NotFound")
  }

  static func retire<T: Sendable>(_ stream: Feed<T>) async {
    let reader = Task {
      for try await _ in stream {}
    }
    reader.cancel()
    _ = await reader.result
  }
}

private final class Replies {
  var codes = [String]()
  func append(_ code: String?) { codes.append(code ?? "ok") }
}
