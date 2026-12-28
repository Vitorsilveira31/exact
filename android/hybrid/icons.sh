# The app's icon, and the names of the icons that a person can choose (LLP 1163). `build.sh` sources
# this file once it has made $nv_stage.

icon_res="$nv_stage/icon"
if [ -n "$play_input" ]; then
    # A Play worker adds the app's icon. The names are part of the folder that its receipt covers.
    host_tool exact-android-tool record-icons "$app_dir" play
else
    host_tool exact-android-tool stage-icon "$app_dir" "$icon_res"
    if [ -d "$icon_res" ]; then export EXACT_ANDROID_ICON="$icon_res"; fi
fi

# Runs once the APK is published. A development host is for this machine, so it records no name. The
# note of a new name goes with the steps, which `exact build` shows also when the build succeeds.
record_published_icons() {
    [ "$development" = 1 ] || host_tool exact-android-tool record-icons "$app_dir" apk >&3
}
