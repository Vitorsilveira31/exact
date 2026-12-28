import Foundation

struct ExactSceneFormControl {
  let flags: UInt32
  let min: Float
  let max: Float
  var step: Float = 0
}

let local = Date.ISO8601FormatStyle(timeZone: .current).year().month().day()
let year = ExactSceneFormControl(flags: 24, min: 19723, max: 20088)
let leap = PickerValue(.day, text: "2024-02-29", bounds: year)
precondition(leap.calendar.identifier == .gregorian && leap.calendar.timeZone == .current)
precondition(leap.title == leap.chosen.formatted(date: .abbreviated, time: .omitted))
let english = PickerValue(.day, text: "2024-02-29", bounds: year, locale: Locale(identifier: "en"))
let arabic = PickerValue(.day, text: "2024-02-29", bounds: year, locale: Locale(identifier: "ar"))
precondition(english.title?.contains("Feb") == true && arabic.title?.contains("فبراير") == true)
precondition(english.chosen == arabic.chosen && arabic.chosen == leap.chosen)
let instant = ISO8601DateFormatter().date(from: "2026-12-17T17:43:00Z")!
precondition(leap.calendar.startOfDay(for: instant) == Calendar.current.startOfDay(for: instant))
precondition(leap.valid && local.format(leap.chosen) == "2024-02-29")
precondition(local.format(leap.lower!) == "2024-01-01")
precondition(local.format(leap.upper!) == "2024-12-31")
for (value, expected) in [("2023-12-31", "2024-01-01"), ("2025-01-01", "2024-12-31")] {
  let day = PickerValue(.day, text: value, bounds: year)
  precondition(day.valid && local.format(day.chosen) == expected)
}
for value in [
  "2026-03-08", "2026-04-02", "2024-03-10", "2024-11-03", "2018-11-04", "1969-12-31", "2019-12-30",
] {
  let day = PickerValue(.day, text: value, bounds: nil)
  precondition(day.valid && local.format(day.chosen) == value)
  precondition(PickerValue.display(day.chosen, .day) == value)
  let parts = day.calendar.dateComponents([.year, .month, .day], from: day.chosen)
  precondition(day.selectedDay(parts) == value)
}
// In São Paulo the last allowed day started at 01:00.
let limit = ExactSceneFormControl(flags: 16, min: 0, max: 17839)
let bounded = PickerValue(.day, text: "2018-11-04", bounds: limit)
precondition(bounded.selectedDay(.init(year: 2018, month: 11, day: 4)) == "2018-11-04")
precondition(bounded.selectedDay(.init(year: 2018, month: 11, day: 5)) == nil)
for bad in ["2023-02-29", "2024-1-2", "0000-01-01", "2024-03-10T00:00:00Z", ""] {
  let before = Date()
  let day = PickerValue(.day, text: bad, bounds: nil)
  precondition(!day.valid && day.lower == nil && day.upper == nil)
  precondition([before, Date()].contains { local.format($0) == local.format(day.chosen) })
  precondition(day.chosen == day.calendar.startOfDay(for: day.chosen))
}

let limits = ExactSceneFormControl(flags: 24, min: 0, max: 1439)
for (value, minutes) in [("12:30", 750), ("00:00", 0), ("23:59", 1439), ("02:30", 150)] {
  let time = PickerValue(.time, text: value, bounds: limits)
  precondition(time.calendar.timeZone == .gmt && time.title != nil)
  precondition(PickerValue.display(time.chosen, .time) == value)
  precondition(time.chosen.timeIntervalSince1970 == Double(minutes * 60))
  precondition(time.lower?.timeIntervalSince1970 == 0)
  precondition(time.upper?.timeIntervalSince1970 == 86340)
}
// Every quarter of an hour from 08:00 to the last one before 17:50.
let quarters = ExactSceneFormControl(flags: 24, min: 480, max: 1070, step: 15)
for (value, offered) in [("08:07", "08:00"), ("08:15", "08:15"), ("18:00", "17:45")] {
  let time = PickerValue(.time, text: value, bounds: quarters)
  precondition(time.minuteStep == 15 && PickerValue.display(time.chosen, .time) == offered)
}
let beforeEpoch = PickerValue(
  .dateTime, text: "1969-12-31T23:50", bounds: .init(flags: 0, min: 0, max: 0, step: 15))
precondition(PickerValue.display(beforeEpoch.chosen, .dateTime) == "1969-12-31T23:45")
let single = ExactSceneFormControl(flags: 24, min: 75, max: 75)
for invalid in ["", "1:00", "24:00", "00:60", "12:30:20", "11.30"] {
  let time = PickerValue(.time, text: invalid, bounds: single)
  precondition(!time.valid && time.title == nil)
  precondition(PickerValue.display(time.chosen, .time) == "01:15")
}
// An overnight range is one span that ends on the next day.
let overnight = ExactSceneFormControl(flags: 24, min: 1380, max: 120)
for (value, shown) in [
  ("01:30", "01:30"), ("23:00", "23:00"), ("02:00", "02:00"), ("12:00", "23:00"), ("", nil),
] {
  let time = PickerValue(.time, text: value, bounds: overnight)
  precondition(shown == nil || PickerValue.display(time.chosen, .time) == shown)
  precondition(time.lower?.timeIntervalSince1970 == 82800)
  precondition(time.upper?.timeIntervalSince1970 == 93600)
  precondition(time.lower! <= time.chosen && time.chosen <= time.upper!)
}
// The last quarter before 00:05 is midnight.
let midnight = ExactSceneFormControl(flags: 24, min: 1320, max: 5, step: 15)
for (value, offered) in [("00:05", "00:00"), ("23:50", "23:45"), ("00:20", "22:00")] {
  let time = PickerValue(.time, text: value, bounds: midnight)
  precondition(PickerValue.display(time.chosen, .time) == offered)
}

// The bounds are 2027-01-08T23:30 and 2027-01-09T01:00, one interval on two days in every zone.
func bounds(_ days: ClosedRange<Float>, _ minutes: (UInt32, UInt32)) -> ExactSceneFormControl {
  .init(
    flags: 24 | minutes.0 << 10 | minutes.1 << 21, min: days.lowerBound, max: days.upperBound)
}
let nights = bounds(20826...20827, (1410, 60))
for (text, minutes) in [
  ("2027-01-08T23:30", 29_990_850), ("2027-01-09T00:30", 29_990_910),
  ("2027-01-09T01:00", 29_990_940),
] {
  let value = PickerValue(.dateTime, text: text, bounds: nights)
  precondition(value.valid && value.title != nil && value.calendar.timeZone == .gmt)
  precondition(value.chosen.timeIntervalSince1970 == Double(minutes * 60))
  precondition(PickerValue.display(value.chosen, .dateTime) == text)
}
for (text, clamped) in [
  ("2027-01-08T23:29", "2027-01-08T23:30"), ("2027-01-08T00:30", "2027-01-08T23:30"),
  ("2027-01-09T01:01", "2027-01-09T01:00"),
] {
  let value = PickerValue(.dateTime, text: text, bounds: nights)
  precondition(value.valid && PickerValue.display(value.chosen, .dateTime) == clamped)
}
// A wall time that the local clock skips is still a value.
for text in ["2027-03-14T02:30", "2018-11-04T00:30", "1500-03-01T10:00", "0001-01-01T00:00"] {
  let value = PickerValue(.dateTime, text: text, bounds: nil)
  precondition(value.valid && PickerValue.display(value.chosen, .dateTime) == text)
}
for bad in [
  "", "2027-01-09", "2027-01-09 00:30", "2027-01-09T00:30:00", "2027-02-29T00:30",
  "2027-01-09T24:00", "1500-02-29T10:00", "1582-10-10T10:00",
] {
  precondition(!PickerValue(.dateTime, text: bad, bounds: nil).valid, bad)
}
let sampled = PickerValue(.dateTime, text: "", bounds: nil).chosen
let wall = Date().addingTimeInterval(Double(TimeZone.current.secondsFromGMT()))
precondition(sampled.timeIntervalSince1970.truncatingRemainder(dividingBy: 60) == 0)
precondition((-1...61).contains(wall.timeIntervalSince(sampled)))
let backwards = PickerValue(.dateTime, text: "", bounds: bounds(20827...20827, (60, 30)))
precondition(!backwards.emptyRange && backwards.lower != nil && backwards.upper == nil)
precondition(
  PickerValue(.dateTime, text: "", bounds: bounds(-141437...(-141428), (0, 0))).emptyRange)

// Epoch days use the Gregorian leap rule even before Apple's calendar cutover.
let historical = ExactSceneFormControl(flags: 24, min: -171664, max: -171664)
let clamped = PickerValue(.day, text: "1499-12-31", bounds: historical)
precondition(PickerValue.display(clamped.chosen, .day) == "1500-01-01")
precondition(!PickerValue(.day, text: "1500-02-29", bounds: nil).valid)
// The year before 1 is written 0001 as well.
let start = PickerValue(.dateTime, text: "0001-01-01T00:00", bounds: nil)
precondition(start.valid)
precondition(PickerValue.display(start.chosen.addingTimeInterval(-60), .dateTime) == nil)
precondition(PickerValue(.day, text: "1200-02-29", bounds: nil).valid)

let first = PickerValue(.day, text: "0001-01-01", bounds: nil)
precondition(first.valid && first.chosen == first.calendar.startOfDay(for: first.chosen))
if TimeZone.current.identifier == "Pacific/Apia" {
  let gap = ExactSceneFormControl(flags: 24, min: 15338, max: 15338)
  precondition(PickerValue(.day, text: "2011-12-30", bounds: gap).emptyRange)
}

let skipped = ExactSceneFormControl(flags: 24, min: -141437, max: -141428)
let gap = PickerValue(.day, text: "1582-10-10", bounds: skipped)
precondition(gap.emptyRange && gap.lower == gap.chosen && gap.upper == gap.chosen)
let cutover = PickerValue(.day, text: "1582-10-10", bounds: nil)
precondition(!cutover.valid && PickerValue.display(cutover.chosen, .day) == "1582-10-15")
