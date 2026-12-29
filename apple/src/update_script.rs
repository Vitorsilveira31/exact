use exact_js_ibex::IbexAppCarrier;

/// Evaluate the staged module before first pixel. On failure, copy the diagnostic
/// into the caller's zeroed buffer, up to its capacity.
///
/// # Safety
/// A non-null `ibc` is readable for `len` bytes. `error` is writable for `capacity` bytes.
#[no_mangle]
pub unsafe extern "C" fn exact_ibex_update_loads(
    ibc: *const u8,
    len: usize,
    error: *mut u8,
    capacity: usize,
) -> bool {
    if ibc.is_null() || len == 0 || error.is_null() {
        return false;
    }
    let bytes = std::slice::from_raw_parts(ibc, len);
    match IbexAppCarrier::verify_update_load::<{ cfg!(exact_app_http) }, { cfg!(exact_app_secrets) }>(
        bytes,
    ) {
        Ok(()) => true,
        Err(why) => {
            std::ptr::copy_nonoverlapping(why.as_ptr(), error, capacity.min(why.len()));
            false
        }
    }
}
