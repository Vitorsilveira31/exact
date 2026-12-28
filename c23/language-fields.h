// The shared field indices address only an app's selected CLDR records.
// Templates with a companion names/periods array keep it in the next field.
#define FORMAT_FIELDS(X) \
    X(digits) X(decimal) X(group) X(grouping) X(decimalStyle) X(percent) X(currencyTemplates) \
    X(currencies) X(compact) X(plurals) X(fileSizes) \
    X(medium) X(mediumNames) X(monthYear) X(monthYearNames) X(short) X(shortNames) X(weekdays) \
    X(time) X(timePeriods) X(time12) X(time12Periods) X(time23) X(time23Periods) X(dateTime) \
    X(days) X(weekdayDate) X(weekdayDateNames) X(weekdayYear) X(weekdayYearNames) X(weekdayLabels) \
    X(monthDay) X(monthDayNames) X(time2Digit) X(time2DigitPeriods) X(time2Digit12) X(time2Digit12Periods) \
    X(time2Digit23) X(time2Digit23Periods) X(weekdaysNarrow) X(months) X(monthsShort) X(weekdaysShort) \
    X(ranges) X(full) X(durations) X(relativeTimes)
#define FORMAT_INDEX(field) LF_##field,
enum LanguageField { FORMAT_FIELDS(FORMAT_INDEX) LF_COUNT };
#undef FORMAT_INDEX
