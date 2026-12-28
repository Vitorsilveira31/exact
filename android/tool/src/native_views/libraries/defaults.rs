//! The shrinker rules that every library counts on (LLP 1172.008.003 D3).

use super::{Rules, Runtime};

/// The rules of Android's `proguard-android-optimize.txt` and of `androidx.annotation`. They keep
/// what native code, the system and reflection find by name. The host's own rules hold the filters
/// for missing AndroidX classes.
const RULES: [(&str, &str); 11] = [
    (
        "-keepattributes AnnotationDefault,EnclosingMethod,InnerClasses,Signature,\
         RuntimeVisibleAnnotations,RuntimeVisibleParameterAnnotations,RuntimeVisibleTypeAnnotations",
        "",
    ),
    (
        "-keepclassmembers enum ",
        "** { public static **[] values(); public static ** valueOf(java.lang.String); }",
    ),
    (
        "-keepclassmembers class ",
        "** implements android.os.Parcelable { public static final ** CREATOR; }",
    ),
    (
        "-keepclassmembers public class ",
        "** extends android.view.View { void set*(***); *** get*(); }",
    ),
    (
        "-keepclassmembers class ",
        "** extends android.app.Activity { public void *(android.view.View); }",
    ),
    (
        "-keepclassmembers class ",
        "** { @android.webkit.JavascriptInterface <methods>; }",
    ),
    (
        "-keepclasseswithmembernames,includedescriptorclasses class ",
        "** { native <methods>; }",
    ),
    ("-keep @androidx.annotation.Keep class ", "** { *; }"),
    (
        "-keepclasseswithmembers class ",
        "** { @androidx.annotation.Keep <methods>; }",
    ),
    (
        "-keepclasseswithmembers class ",
        "** { @androidx.annotation.Keep <fields>; }",
    ),
    (
        "-keepclasseswithmembers class ",
        "** { @androidx.annotation.Keep <init>(...); }",
    ),
];

pub(super) fn publish(runtime: &mut Runtime) {
    if runtime.classes.is_empty() {
        return;
    }
    // The caller of a native method can be in another archive than its library. Line 0 marks
    // rules that no library wrote.
    runtime.rules.push(Rules {
        source: "Android's default shrinker rules".into(),
        scope: runtime.classes.keys().cloned().collect(),
        directives: (RULES.iter())
            .map(|&(head, spec)| (head.into(), spec.into(), None, 0))
            .collect(),
        omitted: vec![],
    });
}
