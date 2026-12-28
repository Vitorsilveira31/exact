if [ "$offline" = 1 ]; then
    if [ -n "$play_input" ]; then
        echo "Use --out to build an offline APK or omit --offline for --play-input." >&2
        exit 2
    fi
    if [ "$allow_cleartext$all_features" != 00 ]; then
        echo "Remove --allow-cleartext and --all-features or omit --offline." >&2
        exit 2
    fi
    if [ "${delivery_target:-}" = android-arm64 ]; then
        echo "Remove Android delivery.json updates or omit --offline." >&2
        exit 2
    fi
fi

stage_event_streams() {
    # The rows of `event_streams` in `app.json`. The APK carries them, so one host serves every app with
    # the same features.
    EXACT_EVENT_STREAMS=$(host_tool exact-android-tool event-streams "$stage/assets/app.plan" "$app_dir")
    has_event_streams=0
    if [ "$offline" = 1 ] && [ -n "$EXACT_EVENT_STREAMS" ]; then
        echo "Remove event_streams or omit --offline." >&2
        exit 2
    fi
    if [ -n "$EXACT_EVENT_STREAMS" ]; then
        has_event_streams=1
        printf '%s' "$EXACT_EVENT_STREAMS" > "$stage/assets/event-streams"
    fi
    has_socket_streams=0
    if printf '%s\n' "$EXACT_EVENT_STREAMS" | grep -q ' socket$'; then has_socket_streams=1; fi
}

check_offline_apk() {
    if [ "$offline" = 1 ]; then
        permissions=$("$build_tools/aapt2" dump permissions "$stage/signed.apk")
        case "$permissions" in
            *"name='android.permission.INTERNET'"*|*"name='android.permission.ACCESS_NETWORK_STATE'"*)
                echo "The signed APK requests network access. Remove the request or omit --offline." >&2
                exit 1 ;;
        esac
    fi
}
