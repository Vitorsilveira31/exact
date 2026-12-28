# The home screen widgets of an app whose app.json has `widgets` (LLP 1126.000 D16). `build.sh`
# sources this file before the resources of Android libraries, which it adds the widgets' to.
# The APK of an app without one holds nothing of them (P9).

has_widgets=0 widget_pictures=0 widget_choices=0 widget_painters=
# With a reason to leave the widgets out, the tool warns of it and does not check what they draw.
no_widgets=""
if [ "$installed$export_kit" != 0 ]; then
    no_widgets="this toolchain has no widget library. Build it from a source checkout"
elif [ "$has_delivery" = 1 ]; then
    no_widgets="a signed update cannot replace their plans yet"
fi
widget_facts=$(host_tool exact-android-tool \
    stage-widgets "$app_dir" "$stage/assets/app.plan" "$nv_stage/widgets" "$no_widgets")
eval "$widget_facts"
if [ "$has_widgets" = 1 ]; then
    cp -R "$nv_stage/widgets/assets/widgets" "$stage/assets/"
    export EXACT_ANDROID_WIDGETS="$nv_stage/widgets/res"
fi

widget_library() {
    [ "$has_widgets" = 1 ] || return 0
    echo "[2f/6] Building libexact_widget.so for the widgets of app.json..." >&3
    host_library widget WidgetNative "--cfg exact_native --cfg exact_typography --cfg exact_canvas_images --cfg exact_android_canvas --cfg exact_background_layers -C force-unwind-tables=no -C link-arg=-Wl,--no-eh-frame-hdr"
}

# Selects the sources that paint what a widget draws and the app does not. The app's library is built by
# now, without them.
widget_painters() {
    has_symbols=$has_images
    for painter in $widget_painters; do eval "$painter=1"; done
}

widget_resources() {
    [ "$has_widgets" = 1 ] || return 0
    # With libraries, their archive has these resources too.
    [ -f "$nv_stage/src/resources.zip" ] ||
        "$build_tools/aapt2" compile --dir "$EXACT_ANDROID_WIDGETS" -o "$stage/widgets.zip"
    python3 -I - "$stage/AndroidManifest.xml" "$nv_stage/widgets/components.xml" <<'PYEOF'
from pathlib import Path
import sys
manifest, components = map(Path, sys.argv[1:])
end = "</application>"
manifest.write_text(manifest.read_text().replace(end, components.read_text() + end))
PYEOF
}
