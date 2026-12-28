package android.text.format;

import java.util.Locale;

public class DateFormat {
    public static String getBestDateTimePattern(Locale locale, String skeleton) {
        return locale.getCountry().equals("US") ? "h a" : "HH";
    }
}
