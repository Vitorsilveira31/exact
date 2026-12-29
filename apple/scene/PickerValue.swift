import Foundation

/// Day pickers show local Gregorian days. The others anchor their wall time in UTC, where no
/// clock change skips or repeats an hour.
struct PickerValue: Equatable {
  enum Kind { case day, time, dateTime }

  let kind: Kind
  let calendar: Calendar
  /// The language that the document chose. Without one the picker follows the system.
  let locale: Locale?
  let lower: Date?, upper: Date?
  /// The minutes between two offered times, which count from the hour.
  let minuteStep: Int
  let dayStep: Int
  let dayBase: Int
  private let initial: Date?
  let valid: Bool, emptyRange: Bool

  private static func formatter(_ format: String, proleptic: Bool = false) -> DateFormatter {
    let f = DateFormatter()
    f.locale = Locale(identifier: "en_US_POSIX")
    f.calendar = Calendar(identifier: .gregorian)
    f.calendar.timeZone = .gmt
    f.timeZone = .gmt
    f.defaultDate = Date(timeIntervalSince1970: 0)
    f.dateFormat = format
    if proleptic { f.gregorianStartDate = .distantPast }
    return f
  }

  private static let clock = formatter("HH:mm")
  private static let day = formatter("yyyy-MM-dd")
  private static let scene = formatter("yyyy-MM-dd", proleptic: true)
  private static let stamp = formatter("yyyy-MM-dd'T'HH:mm")
  private static let sceneStamp = formatter("yyyy-MM-dd'T'HH:mm", proleptic: true)
  private static let utc: Calendar = day.calendar
  private static let cutover = Date(timeIntervalSince1970: -141_427 * 86_400)

  /// An overnight time range ends on the next day, and so do its times after midnight.
  private static func placed(_ time: Date, until upper: Date?, _ minutes: Int) -> Date {
    let next = time.addingTimeInterval(86_400)
    return upper.map { stepped(next, minutes) <= $0 } == true ? next : time
  }

  private static func stepped(
    _ time: Date, _ minutes: Int, _ rule: FloatingPointRoundingRule = .down
  ) -> Date {
    guard minutes > 1 else { return time }
    let step = Double(minutes) * 60
    return Date(timeIntervalSince1970: (time.timeIntervalSince1970 / step).rounded(rule) * step)
  }

  func stepped(_ time: Date, _ rule: FloatingPointRoundingRule) -> Date {
    Self.stepped(time, minuteStep, rule)
  }

  init(_ kind: Kind, text: String, bounds: ExactSceneFormControl?, locale: Locale? = nil) {
    self.kind = kind
    let step = max(1, Int(bounds?.step ?? 0))
    dayStep = kind == .day ? step : 1
    dayBase = (bounds?.flags ?? 0) & 8 == 0 ? 0 : Int(bounds!.min)
    let minuteStep = kind == .day ? 1 : step
    self.minuteStep = minuteStep
    let local = Calendar(identifier: .gregorian)
    var display = kind == .day ? local : Self.utc
    if let locale { display.locale = locale }
    calendar = display
    self.locale = locale
    let format =
      switch kind {
      case .day: Self.scene
      case .time: Self.clock
      case .dateTime: Self.sceneStamp
      }
    // Epoch days are proleptic. Native calendars switch from Julian October 4 to Gregorian 15.
    func native(_ date: Date, last: Bool = false) -> Date {
      guard kind != .time else { return date }
      var shown = date
      if date.timeIntervalSince(Self.cutover) < -10 * 86_400 {
        shown = Self.formatter(for: kind).date(from: format.string(from: date)) ?? date
      } else if date < Self.cutover {
        shown =
          last ? Self.cutover.addingTimeInterval(kind == .day ? -86_400 : -60) : Self.cutover
      }
      guard kind == .day else { return shown }
      let parts = Self.utc.dateComponents([.year, .month, .day], from: shown)
      let start = local.date(from: parts) ?? shown
      // A time zone can skip a civil day. Round an upper bound back to the last local day.
      if last && local.component(.day, from: start) != parts.day {
        return local.startOfDay(for: start.addingTimeInterval(-1))
      }
      return start
    }
    func bound(_ flag: UInt32, _ raw: Float?, minutes: UInt32) -> Date? {
      guard let raw, let bounds, bounds.flags & flag != 0 else { return nil }
      let minute = kind == .dateTime ? Double(bounds.flags >> minutes & 0x7ff) : 0
      let time = Date(
        timeIntervalSince1970: Double(raw) * (kind == .time ? 60 : 86_400) + minute * 60)
      return Self.stepped(time, minuteStep)
    }
    let first = bound(8, bounds?.min, minutes: 10)
    let last = bound(16, bounds?.max, minutes: 21)
    lower = first.map { native($0) }
    let end = last.map { native($0, last: true) }
    let reversed = if let lower, let end { lower > end } else { false }
    emptyRange = if reversed, let first, let last { first <= last } else { false }
    let next = kind == .time ? end?.addingTimeInterval(86_400) : nil
    upper = emptyRange ? lower : (reversed ? next : end)
    let parsed = text.utf8.count == Self.length(kind) ? format.date(from: text) : nil
    if let date = parsed, format.string(from: date) == text {
      let value = kind == .time ? Self.placed(date, until: upper, minuteStep) : native(date)
      initial = value
      valid = !emptyRange && Self.display(value, kind) == text
    } else {
      valid = false
      initial = kind == .day ? local.startOfDay(for: Date()) : nil
    }
  }

  // Sample an unset time when the editor opens. A clock tick cannot invalidate an open edit.
  var chosen: Date {
    var value: Date
    if let initial {
      value = initial
    } else {
      let now = Date()
      let wall = now.timeIntervalSince1970 + Double(TimeZone.current.secondsFromGMT(for: now))
      let minute = Date(timeIntervalSince1970: (wall / 60).rounded(.down) * 60)
      value =
        kind == .dateTime
        ? minute
        : Self.placed(
          Date(timeIntervalSince1970: minute.timeIntervalSince(Self.utc.startOfDay(for: minute))),
          until: upper, minuteStep)
    }
    if let lower { value = max(lower, value) }
    return stepped(min(upper ?? value, value), .down)
  }

  var title: String? {
    guard valid else { return nil }
    return chosen.formatted(
      Date.FormatStyle(
        date: kind == .time ? .omitted : .abbreviated, time: kind == .day ? .omitted : .shortened,
        locale: locale ?? .autoupdatingCurrent, calendar: calendar, timeZone: calendar.timeZone))
  }

  /// UIKit can abort while preparing October 1582, even for a later visible month.
  /// Apply the locale first so it cannot restore a four-day minimum for the first week.
  var dayGrid: Calendar {
    var grid = calendar
    if (grid.locale?.identifier ?? "").isEmpty { grid.locale = .current }
    grid.minimumDaysInFirstWeek = 1
    return grid
  }

  /// Include the entire upper day. Without limits the date syntax allows years 1 through 9999.
  var availableDays: DateInterval? {
    guard !emptyRange,
      let first = lower ?? calendar.date(from: DateComponents(year: 1, month: 1, day: 1)),
      let after = upper.flatMap({ calendar.dateInterval(of: .day, for: $0)?.end })
        ?? calendar.date(from: DateComponents(year: 10000, month: 1, day: 1)), first < after
    else { return nil }
    return DateInterval(start: first, end: after.addingTimeInterval(-1))
  }

  func selectedDay(_ date: Date) -> String? {
    selectedDay(calendar.dateComponents([.year, .month, .day], from: date))
  }

  /// Suggest the preceding step in a field that cannot display an empty selection.
  var suggestedDay: Date {
    let date = chosen
    guard dayStep > 1, let text = Self.display(date, .day, zone: calendar.timeZone),
      let day = Self.scene.date(from: text)
    else { return date }
    let index = Int(day.timeIntervalSince1970 / 86_400)
    let remainder = ((index - dayBase) % dayStep + dayStep) % dayStep
    if remainder == 0 { return date }
    for offset in [-remainder, dayStep - remainder] {
      let candidate = Date(timeIntervalSince1970: Double(index + offset) * 86_400)
      guard Self.utc.component(.era, from: candidate) == 1 else { continue }
      let stamp = Self.scene.string(from: candidate)
      guard stamp.utf8.count == 10, let native = Self.day.date(from: stamp),
        let local = calendar.date(
          from: Self.utc.dateComponents([.year, .month, .day], from: native)),
        selectedDay(local) == stamp
      else { continue }
      return local
    }
    return date
  }

  func selectedDay(_ day: DateComponents) -> String? {
    guard let date = calendar.date(from: day), availableDays?.contains(date) == true,
      calendar.component(.day, from: date) == day.day
    else { return nil }
    guard let text = Self.display(date, .day, zone: calendar.timeZone) else { return nil }
    // The scene counts civil days on the proleptic Gregorian calendar, even across clock changes.
    if dayStep > 1 {
      guard let day = Self.scene.date(from: text),
        (Int(day.timeIntervalSince1970 / 86_400) - dayBase).isMultiple(of: dayStep)
      else { return nil }
    }
    return text
  }

  private static func formatter(for kind: Kind) -> DateFormatter {
    switch kind {
    case .day: day
    case .time: clock
    case .dateTime: stamp
    }
  }

  private static func length(_ kind: Kind) -> Int {
    switch kind {
    case .day: 10
    case .time: 5
    case .dateTime: 16
    }
  }

  static func display(_ value: Date, _ kind: Kind, zone: TimeZone = .current) -> String? {
    let offset = kind == .day ? zone.secondsFromGMT(for: value) : 0
    let wall = value.addingTimeInterval(Double(offset))
    let text = formatter(for: kind).string(from: wall)
    guard text.utf8.count == length(kind), utc.component(.era, from: wall) == 1 else {
      return nil
    }
    if text.dropFirst(2).hasPrefix("00-02-29"), utc.component(.year, from: wall) % 400 != 0 {
      return nil
    }
    return text
  }
}
