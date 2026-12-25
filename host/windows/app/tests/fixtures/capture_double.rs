unsafe fn take(area: RECT) -> Result<(Pixels, POINT), String> {
    static CALLS: std::sync::atomic::AtomicU32 = std::sync::atomic::AtomicU32::new(0);
    if CALLS.fetch_add(1, std::sync::atomic::Ordering::Relaxed) == 1 {
        return Err("The second call is refused.".into());
    }
    // The displays of this computer, without a picture of them.
    let real = connected();
    let edges = |edge: fn(&Display) -> i32| real.iter().map(edge);
    let at = |index| GetSystemMetrics(index);
    let (left, top) = (at(SM_XVIRTUALSCREEN), at(SM_YVIRTUALSCREEN));
    let right = left + at(SM_CXVIRTUALSCREEN);
    let bottom = top + at(SM_CYVIRTUALSCREEN);
    let found = edges(|d| d.area.left).min() == Some(left)
        && edges(|d| d.area.top).min() == Some(top)
        && edges(|d| d.area.right).max() == Some(right)
        && edges(|d| d.area.bottom).max() == Some(bottom);
    let first = found && real[0].primary && (real[0].area.left, real[0].area.top) == (0, 0);
    let aware = GetAwarenessFromDpiAwarenessContext(GetThreadDpiAwarenessContext());
    if !first || real[0].scale < 1. || aware != DPI_AWARENESS_PER_MONITOR_AWARE {
        return Err("The displays of this computer are not found.".into());
    }
    let mut info: BITMAPINFO = std::mem::zeroed();
    info.bmiHeader.biSize = size_of::<BITMAPINFOHEADER>() as u32;
    (info.bmiHeader.biWidth, info.bmiHeader.biHeight) = (320, -180);
    (info.bmiHeader.biPlanes, info.bmiHeader.biBitCount) = (1, 32);
    let mut bits = null_mut();
    let dc = CreateCompatibleDC(null_mut());
    let bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &mut bits, null_mut(), 0);
    for at in 0..320 * 180 {
        let color = (at % 320) << 16 | (at / 320) << 4;
        bits.cast::<u32>().add(at).write(color as u32);
    }
    SelectObject(dc, bitmap);
    // Its top left pixel is at -120, -20, as on a screen with a display on the left.
    SetViewportOrgEx(dc, -area.left, -area.top, null_mut());
    let pixels = Pixels::copy(dc, area);
    DeleteDC(dc);
    DeleteObject(bitmap);
    Ok((pixels?, POINT { x: -60, y: 40 }))
}

unsafe fn displays() -> Vec<Display> {
    let display = |left, top, right, bottom, scale| Display {
        area: RECT {
            left,
            top,
            right,
            bottom,
        },
        scale,
        primary: left == 0,
    };
    vec![display(0, 0, 200, 160, 1.), display(-120, -20, 0, 70, 1.5)]
}
