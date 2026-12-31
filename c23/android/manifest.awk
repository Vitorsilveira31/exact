# Read the generated feature flags before emitting the app's manifest.
FILENAME == ARGV[1] {
    if ($1 == "#define") has[$2] = 1
    next
}

function permission(name) {
    print "    <uses-permission android:name=\"android.permission." name "\" />"
}

/<application / {
    if (has["EX_HTTP_SOURCES"] || has["EX_REMOTE_VIDEO"] || has["EX_STREAMS"] || has["EX_STORM"] ||
        has["EX_MAP"] || has["EX_LIVE_SOCKET"] || has["EX_SENTRY"] || has["EX_VIEWER"])
        permission("INTERNET")
    if (has["EX_STOCK"] || has["EX_FRAME"]) {
        permission("CAMERA")
        print "    <uses-feature android:name=\"android.hardware.camera\" android:required=\"false\" />"
    }
    if (has["EX_GEO"] || has["EX_FENCES"]) {
        permission("ACCESS_COARSE_LOCATION")
        permission("ACCESS_FINE_LOCATION")
    }
    if (has["EX_FENCES"]) permission("ACCESS_BACKGROUND_LOCATION")
    if (has["EX_FENCES"] || has["EX_ACTIVITIES"]) permission("POST_NOTIFICATIONS")
    if (has["EX_CONTACTS"]) {
        permission("READ_CONTACTS")
        permission("READ_CALENDAR")
        permission("WRITE_CALENDAR")
    }
    if (custom) sub(/<application /, "<application android:name=\"dev.exact.c23.ExactApplication\" ")
}

/<activity / && has["EX_FENCES"] {
    print "        <receiver android:name=\".Fences\" android:exported=\"false\" />"
}

/<\/activity>/ && has["EX_SHEET"] {
    print "            <intent-filter>"
    print "                <action android:name=\"android.intent.action.VIEW\" />"
    print "                <category android:name=\"android.intent.category.DEFAULT\" />"
    print "                <data android:scheme=\"content\" android:mimeType=\"text/csv\" />"
    print "                <data android:scheme=\"content\" android:mimeType=\"text/tab-separated-values\" />"
    print "            </intent-filter>"
}

{ print }
