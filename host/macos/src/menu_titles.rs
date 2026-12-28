//! Titles of the standard menus in the language of the app (LLP 1253.001 D1).

/// The languages an app can show: its strings tables, base first, or the `lang` of an app with one.
pub(crate) fn languages<'a>(plan: &'a exact_plan::Plan, lang: &'a str) -> Vec<&'a str> {
    if plan.locales.len() < 2 {
        return vec![lang];
    }
    (plan.locales.iter())
        .map(|table| plan.str(table.name))
        .collect()
}

/// Titles by English name. Empty for a language with no table, whose menus stay in English.
/// Use the words macOS uses for the same items. `%@` stands for the name of the app.
pub(crate) fn for_language(lang: &str) -> &'static [(&'static str, &'static str)] {
    let primary = lang.split('-').next().unwrap_or(lang);
    if !primary.eq_ignore_ascii_case("ja") {
        return &[];
    }
    &[
        ("File", "ファイル"),
        ("Edit", "編集"),
        ("View", "表示"),
        ("Go", "移動"),
        ("Window", "ウインドウ"),
        ("Help", "ヘルプ"),
        ("Settings…", "設定…"),
        ("Services", "サービス"),
        ("Hide %@", "%@を非表示"),
        ("Hide Others", "ほかを非表示"),
        ("Show All", "すべてを表示"),
        ("Quit %@", "%@を終了"),
        ("Open…", "開く…"),
        ("New Document from Selection", "選択部分から新規書類"),
        ("Save", "保存"),
        ("Save As…", "別名で保存…"),
        ("Undo", "取り消す"),
        ("Redo", "やり直す"),
        ("Cut", "カット"),
        ("Copy", "コピー"),
        ("Paste", "ペースト"),
        ("Paste and Match Style", "ペーストしてスタイルを合わせる"),
        ("Delete", "削除"),
        ("Select All", "すべてを選択"),
        ("Copy Link", "リンクをコピー"),
        ("Copy Email Address", "メールアドレスをコピー"),
        ("Show Sidebar", "サイドバーを表示"),
        ("Hide Sidebar", "サイドバーを非表示"),
        ("Table View", "表で表示"),
        ("Focus Editor", "エディタに移動"),
        ("Reset Pane Widths", "パネルの幅をリセット"),
        ("Close", "閉じる"),
        ("Minimize", "しまう"),
    ]
}
