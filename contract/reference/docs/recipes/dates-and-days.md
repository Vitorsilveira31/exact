<!-- Published on exact.expo.dev. Keep contributor notes, LLPs, and checklists in README.md or issues/. -->

# Recipe: dates and days

Show today's date, key entries by calendar day and label them Today or Yesterday in the person's own time zone.

**Targets** Web, iOS, Android, macOS

The date is `time.epochAtZero + performanceNow()`, with the reserved `exactTime()`
source. A day is a key, `"2026-03-14"`, in the person's own time zone.

```contract
type Time = {
  epochAtZero: number,
  utcOffset: number,
  timeZone: string,
}

component Habit:
  state now = 0
  state doneDays = []
  state lastAt = 0
  resource time = exactTime() as shape Time
  derive shown = time.epochAtZero + now
  derive today = formatDate(shown, time.utcOffset, "iso")
  derive yesterday = calendarAdd(today, -1, "days") ?? ""
  task tick mount:
    every(60000, step)
  action step:
    now = performanceNow()
  action markDone:
    let at = time.epochAtZero + performanceNow()
    now = performanceNow()
    doneDays = doneDays.concat([formatDate(at, time.utcOffset, "iso")])
    lastAt = at
  view:
    column padding=16 gap=8:
      text formatDate(shown, time.utcOffset, "medium") role="heading" aria-level=2 testId="today"
      if doneDays.includes(today):
        text "Done today" testId="status"
      elif doneDays.includes(yesterday):
        text "Done yesterday" testId="status"
      else:
        text "Not done yet" testId="status"
      if lastAt > 0:
        text `Last done ${formatDay(lastAt, shown, time.timeZone, "day-time")}` testId="last"
      button press=markDone disabled=doneDays.includes(today) buttonStyle="filled" testId="done":
        text "Mark Done"
```

```contract-test
test "the day turns over at local midnight":
  epoch "2026-03-15T06:30:00Z"
  time-zone "America/Los_Angeles"
  expect text "today" == "Mar 14, 2026"
  tap "done"
  expect text "status" == "Done today"
  clock +3600000
  expect text "today" == "Mar 15, 2026"
  expect text "status" == "Done yesterday"
  expect text "last" == "Last done Yesterday at 11:30 PM"

test "an entry made 30 s after midnight, before the tick, is the new day's":
  epoch "2026-03-15T06:59:50Z"
  time-zone "America/Los_Angeles"
  clock +40000
  expect text "today" == "Mar 14, 2026"
  tap "done"
  expect state doneDays.0 == "2026-03-15"
  expect text "status" == "Done today"
```

- **The write reads the clock itself.** The ticked `now` can lag a minute, so an
  entry keyed by `today` at midnight lands on yesterday: the action takes
  `let at = time.epochAtZero + performanceNow()` and keys `formatDate(at, time.utcOffset, "iso")`.
- A derive of the clock doesn't update by itself: keep the time in state a
  `task … every` writes; `performanceNow()` is 0 at each launch.
- `"iso"` is the day key, compared as text. A label is `formatDay(then, shown, time.timeZone,
  mode)`, never `day == today ? "Today" : …`: `"day"` is `Today`, `Yesterday`, `Tomorrow` or `Mar 14, 2026`;
  `"day-time"` adds ` at 11:30 PM`; `"list"` is Mail's; `"section"` a chat's separator.
- Without a `strings/<locale>.json` table, dates and times are as in American English on every
  device. For British dates on British devices, put `{}` in `strings/en.json` and
  `strings/en-GB.json`.
- Label an `input type="date"` value with `formatDate(due, 0, "medium")`.
  A `YYYY-MM-DD` key keeps its day at any valid offset; invalid dates print `""`.
- For a month menu, map one day key per month with
  `keys.map(key => formatDate(key, 0, "month"))`. For example,
  `formatDate("2026-12-24", 0, "month")` gives `December` in English,
  `prosinec` in Czech and `декабрь` in Russian. Use `"month-short"` for
  `Dec`. The app chooses the language. The second argument is the offset
  in minutes. Keep the spelling and punctuation of these standalone names.
- For calendar columns, use `formatDate(key, 0, "weekday-short")`.
  December 24, 2026 gives `Thu` in English, `Do` in German and `木` in Japanese.
  Let a screen reader say the whole date with `aria-label=formatDate(key, 0, "full")`,
  which is `Thursday, December 24, 2026` in English and `2026年12月24日 木曜日` in Japanese.
- Show a streak with `formatDateRange(first, last, "medium")`. It prints
  `Sep 3 – 9, 2026`, one date if both keys are the same, and both years for
  `Dec 29, 2026 – Jan 4, 2027`.
- In an app with strings tables, dates, times and numbers print in the
  selected language on every host. `"iso"` is `YYYY-MM-DD` in all of them.
- For a weekly chart, show `formatDate(key, 0, "weekday-narrow")` and set
  `aria-label=formatDate(key, 0, "weekday")` on the same text. For
  `2026-09-03`, the labels are `T` and `Thursday` in English, `木` and
  `木曜日` in Japanese. Narrow labels can repeat, so keep the date as the key.
- Show how long something took with `formatDuration(ms, "short")`, and let a
  screen reader say it in words, as in
  `text formatDuration(ms, "short") aria-label=formatDuration(ms, "long")`. For
  3,660,000 milliseconds the row shows `1 hr 1 min` and reads `1 hour, 1 minute`.
  Use `"hours-minutes-seconds"` as the third argument to add seconds, or
  `"minutes"` for minutes alone. Without it, seconds show only below a minute.
- Say when something is due, or how long ago it was, with
  `relativeTime(due - now)`: `in 5 minutes`, `now`, `5 minutes ago`. With a `ja`
  table these are `5 分後`, `今` and `5 分前`. Keep `now` in one state that a timer
  sets, so that all rows share it. If the timer ticks once a minute, round to
  minutes and no row shows seconds: `relativeTime(round((due - now) / 60000) * 60000)`.
- Move a week back with `calendarAdd(start, -7, "days")`. For each column
  `i` from 0 to 6, `calendarAdd(start, i, "days")` gives that day's key
  even if it has no entries. Use `"months"` or `"years"` to keep the day
  where possible. One month after January 31 is the last day of February.
  An invalid key, a fractional or non-finite count, or a result outside
  years 0000–9999 gives `none`.
- Count calendar days with `calendarDiff(start, end, "days")`. March 7 to March 9
  spans two days even when the clocks move forward. Reversing the keys gives
  `some(-2)`. An invalid key gives `none`.
- `utcOffset` is the current offset. Print the time of a stored entry with
  `formatTime(at, time.timeZone, "short")`, or a time in July reads an hour
  wrong in December. Subtracting 86400000 milliseconds can miss a local day
  when clocks change. Pin `epoch` and `time-zone` in tests. Without them the date is 1970-01-01 UTC.

## Start the week on the person’s first day

`time.firstDayOfWeek` is 1 for Monday through 7 for Sunday. January 1 of year 1
was a Monday, so the number of days since then tells how far back the week
starts. On Sunday, January 3, 2027 a week that starts on Sunday begins on
January 3, and one that starts on Monday begins on December 28, 2026.

**Targets** Web, iOS, Android, macOS

```contract
fn weekStart(day: string, first: number) -> string =
  calendarAdd(day, -(((calendarDiff("0001-01-01", day, "days") ?? 0) + 8 - first) % 7), "days") ?? day

component Week:
  resource time = exactTime()
  derive today = formatDate(time.epochAtZero, time.utcOffset, "iso")
  derive start = weekStart(today, time.firstDayOfWeek)
  view:
    row gap=8:
      for i in range(7) key=i:
        let key = calendarAdd(start, i, "days") ?? start
        text formatDate(key, 0, "weekday-short") testId=`day${i}`
          aria-label=formatDate(key, 0, "full")
      text weekStart(today, 1) testId="monday"
```

```contract-test
test "a week that starts on Sunday, and one that starts on Monday":
  epoch "2027-01-03T12:00:00Z"
  time-zone "UTC"
  expect text "day0" == "Sun"
  expect text "monday" == "2026-12-28"
```

## Start a day at another hour

A reading day can run from 5 AM to the next 5 AM. `timestampAt(day, "05:00",
zone)` gives the instant at which clocks in a named zone show that time, and
the next start comes from `calendarAdd`. In New York the day that starts on
March 7, 2026 has 23 hours and the one that starts on October 31 has 25.

A local time can be missing or occur twice on the day the clocks change, and
then the result is `none`. On March 8 New York has no 02:30, and on November 1
it has two at 01:30. Choose another time for those after `??`.

**Targets** Web, iOS, Android, macOS

```contract
component ReadingDay:
  state day = "2026-03-07"
  derive zone = "America/New_York"
  derive start = timestampAt(day, "05:00", zone) ?? 0
  derive next = timestampAt(calendarAdd(day, 1, "days") ?? day, "05:00", zone) ?? 0
  action autumn:
    day = "2026-10-31"
  view:
    column:
      text `${start} to ${next}` testId="range"
      text `Hours: ${(next - start) / 3600000}` testId="hours"
      button "Autumn" press=autumn testId="autumn"
```

```contract-test
test "a day around a clock change":
  expect text "range" == "1772877600000 to 1772960400000"
  expect text "hours" == "Hours: 23"
  tap "autumn"
  expect text "range" == "1793437200000 to 1793527200000"
  expect text "hours" == "Hours: 25"
```

## Compare days across a clock change

Pass `time.timeZone` where the format takes an offset. Each instant then gets the
offset that the zone had at that instant. In New York, a session at 11:30 PM on
March 7, 2026, used UTC−5. By 3:30 AM the next morning the offset was UTC−4, and
the session still reads “Yesterday at 11:30 PM”. One offset for both, such as
`time.utcOffset`, moves the session past midnight and gives “Today at 12:30 AM”.

A zone is an [IANA name](https://www.iana.org/time-zones). An unknown name prints
`""`. If you stored the offset of each session and want the day where it was
recorded, pass that number for the day key instead.

**Targets** Web, iOS, Android, macOS

```contract
component History:
  resource time = exactTime()
  state thenMs = 1772944200000
  state nowMs = 1772955000000
  view:
    column:
      text formatDate(thenMs, time.timeZone, "iso") testId="key"
      text formatDay(thenMs, nowMs, time.timeZone, "day-time") testId="label"
```

```contract-test
test "a session before the spring change":
  epoch 1772955000000
  time-zone "America/New_York"
  expect text "key" == "2026-03-07"
  expect text "label" == "Yesterday at 11:30 PM"
```
