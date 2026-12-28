use super::*;

const NOW: i64 = 1_800_000_000_000;

/// The header for `path` after a reply to `/account/sign-in` set `lines`.
fn sent(lines: &[&str], path: &str, now: i64) -> String {
    let mut headers = HeaderMap::new();
    for line in lines {
        headers.append("set-cookie", HeaderValue::from_str(line).unwrap());
    }
    let mut jar = Jar::default();
    jar.store(&headers, "127.0.0.1", "/account/sign-in?next=/a/b", NOW);
    let (header, names) = jar.header(path, now);
    assert_eq!(header.is_none(), names.is_empty());
    header.map_or_else(String::new, |h| h.to_str().unwrap().to_owned())
}

#[test]
fn a_cookie_goes_only_to_its_path() {
    for (line, path, applies) in [
        ("s=1; Path=/", "/orders", true),
        ("s=1; Path=/shop", "/shop", true),
        ("s=1; Path=/shop", "/shop?page=2", true),
        ("s=1; Path=/shop", "/shop/orders", true),
        ("s=1; Path=/shop/", "/shop/orders", true),
        ("s=1; Path=/shop", "/shopping", false),
        ("s=1; Path=/shop", "/orders?from=/shop", false),
        ("s=1", "/account/orders", true),
        ("s=1; Path=shop", "/account", true),
        ("s=1", "/orders", false),
    ] {
        let want = if applies { "s=1" } else { "" };
        assert_eq!(sent(&[line], path, NOW), want, "{line} for {path}");
    }
}

#[test]
fn a_cookie_goes_until_it_expires() {
    // NOW is Fri, 15 Jan 2027 08:00:00 GMT.
    for (attributes, after, applies) in [
        ("", i64::MAX, true),
        ("; Max-Age=60", 59_999, true),
        ("; Max-Age=60", 60_000, false),
        ("; Max-Age=0", 0, false),
        ("; Max-Age=-1", 0, false),
        ("; Max-Age=soon", 60_000, true),
        ("; Max-Age=99999999999999999999", 60_000, true),
        ("; Expires=Fri, 15 Jan 2027 08:01:00 GMT", 59_999, true),
        ("; Expires=Fri, 15 Jan 2027 08:01:00 GMT", 60_000, false),
        ("; expires=Friday, 15-Jan-27 08:01:00 GMT", 60_000, false),
        ("; Expires=Fri Jan 15 08:01:00 2027", 59_999, true),
        ("; Expires=Fri Jan 15 08:01:00 2027", 60_000, false),
        ("; Expires=Thu, 01 Jan 1970 00:00:00 GMT", 0, false),
        ("; Expires=tomorrow", 60_000, true),
        (
            "; Max-Age=60; Expires=Thu, 01 Jan 1970 00:00:00 GMT",
            0,
            true,
        ),
    ] {
        let line = format!("s=1; Path=/{attributes}");
        let want = if applies { "s=1" } else { "" };
        let now = NOW.saturating_add(after);
        assert_eq!(sent(&[&line], "/", now), want, "{line} after {after} ms");
    }
}

#[test]
fn a_jar_replaces_orders_and_refuses_cookies() {
    for (lines, want) in [
        (
            &["a=1; Path=/", "b=2; Path=/", "a=3; Path=/"][..],
            "a=3; b=2",
        ),
        (&["a=1; Path=/", "a=2; Path=/account"], "a=2; a=1"),
        (&["a=1; Path=/", "a=; Path=/; Max-Age=0"], ""),
        (&["a = x=y ; Secure; HttpOnly; SameSite=Strict"], "a=x=y"),
        (&["a=1; Domain=127.0.0.1"], "a=1"),
        (&["a=1; Domain=shop.example"], ""),
        (&["nameless", "=nameless"], ""),
    ] {
        assert_eq!(sent(lines, "/account/me", NOW), want, "{lines:?}");
    }
}
